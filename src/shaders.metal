#include <metal_stdlib>
#include <metal_raytracing>
using namespace metal;
using namespace metal::raytracing;

//@@SHARED@@

// ---------- 基础工具 ----------
static float hash1(float x) {
    return fract(sin(x * 127.1 + 3.7) * 43758.5453);
}

static float hash2(float2 p) {
    return fract(sin(dot(p, float2(127.1, 311.7))) * 43758.5453);
}

static float vnoise(float2 p) {
    float2 i = floor(p), f = fract(p);
    f = f * f * (3 - 2 * f);
    return mix(mix(hash2(i), hash2(i + float2(1, 0)), f.x), mix(hash2(i + float2(0, 1)), hash2(i + float2(1, 1)), f.x), f.y);
}

static float fbm(float2 p) {
    float s = 0, a = .5;
    for (int i = 0; i < 4; i++) {
        s += a * vnoise(p);
        p = p * 2.03 + 17.1;
        a *= .5;
    }
    return s;
}

static float3 xform(constant GInst& I, float3 p) {
    return float3(I.m0.xyz) * p.x + float3(I.m1.xyz) * p.y + float3(I.m2.xyz) * p.z + float3(I.m3.xyz);
}

static float3 xdir(constant GInst& I, float3 v) {
    return float3(I.m0.xyz) * v.x + float3(I.m1.xyz) * v.y + float3(I.m2.xyz) * v.z;
}

static float3 skyAmb(constant GUni& U, float3 d) {
    if (d.y < 0) return mix(float3(U.skyHor.xyz), float3(U.ground.xyz), saturate(-d.y * 4));
    float3 c = mix(float3(U.skyHor.xyz), float3(U.skyMid.xyz), smoothstep(0.0, .35, d.y));
    return mix(c, float3(U.skyTop.xyz), smoothstep(.3, 1.0, d.y));
}

static float3 fogColor(constant GUni& U, float3 dir) {
    float s = pow(saturate(dot(dir, float3(U.sunDir.xyz))), 6.0) * U.fogPrm.w;
    return mix(float3(U.fogCol.xyz), float3(U.sunCol.xyz) * .9, s);
}

static float fogAmt(constant GUni& U, float d) {
    return min(U.fogPrm.z, 1 - exp(-max(0.0, d - U.fogPrm.y) * U.fogPrm.x));
}

// 落笔进度：离画面中心越近越早，叠加随机，让画面像是一笔笔铺开
static float appear(constant GUni& U, float3 p, float seed, float layer) {
    if (U.paint.x >= 9) return 1;
    float d = length(p.xz - float2(U.paint.y, U.paint.z)) / U.paint.w;
    if (d > 1.5) d = 1.5 + .7 * (1 - exp(-(d - 1.5) / 1.6)); // 远处压缩，天空最后也能一笔笔画上去
    float a = d * .62 + hash1(seed * 71.3) * .25 + layer + min(p.y, 60.0) * .005;
    return saturate((U.paint.x * 1.35 - a) / .16);
}

// 水面起伏：细浪加上角色荡开的涟漪；返回法线的水平分量
static float2 waterSlope(constant GUni& U, float2 p) {
    float t = U.res.w;
    float2 s = 0;
    float amp = U.waterPrm.z;
    s.x += amp * (sin(p.x * 1.7 + t * 1.1 + p.y * .6) * .5 + sin(p.x * 3.9 - t * 1.7 + p.y * 2.3) * .3);
    s.y += amp * (cos(p.y * 2.3 + t * 1.3 + p.x * .5) * .6 + sin(p.y * 6.1 - t * 2.1 + p.x * 1.3) * .35);
    s += amp * 1.2 * (float2(vnoise(p * 1.3 + t * .23), vnoise(p * 1.3 + 9.2 - t * .21)) - .5);
    for (uint i = 0; i < U.nRing; i++) {
        constant GRing& R = U.ring[i];
        float2 d = p - float2(R.x, R.z);
        float l = length(d) + 1e-4;
        float w = .16 + R.r * .10, x = (l - R.r) / w;
        float k = exp(-x * x) * R.amp;
        s += d / l * k * cos(x * 3.1);
    }
    return s;
}

// ---------- 笔触预处理：变换、裁剪、逐笔光线追踪打光 ----------
struct Cnt {
    atomic_uint n;
};

static float traceShadow(instance_acceleration_structure tlas, float3 o, float3 d, float tmax) {
    ray r;
    r.origin = o;
    r.direction = d;
    r.min_distance = .015;
    r.max_distance = tmax;
    intersector<triangle_data, instancing> it;
    it.accept_any_intersection(true);
    it.assume_geometry_type(geometry_type::triangle);
    it.force_opacity(forced_opacity::opaque);
    return it.intersect(r, tlas, 0xFF).type == intersection_type::none ? 1.0 : 0.0;
}

kernel void prep(uint tid [[thread_index_in_threadgroup]], uint gid [[threadgroup_position_in_grid]], constant GUni& U [[buffer(0)]],
                 const device GStroke* S [[buffer(1)]], constant GInst* IN [[buffer(2)]], const device GChunk* C [[buffer(3)]],
                 device VStroke* O [[buffer(4)]], device Cnt& cnt [[buffer(5)]], instance_acceleration_structure tlas [[buffer(6)]],
                 device float* keys [[buffer(7)]], constant uint& cap [[buffer(8)]]) {
    GChunk ch = C[gid];
    if (tid >= ch.count) return;
    const device GStroke& s = S[ch.start + tid];
    constant GInst& I = IN[ch.inst];
    uint fl = s.flags | I.flags;
    float t = U.res.w, sc = I.scale;
    float3 p = xform(I, float3(s.p)), n = normalize(xdir(I, float3(s.n))), tg = xdir(I, float3(s.t));
    tg /= max(1e-5, length(tg));
    float len = s.len * sc, wid = s.wid * sc, alpha = I.tint.w;
    float3 eye = float3(U.eye.xyz);

    // 水面笔触：缓慢左右漂移，并有明灭周期，形成波光
    if (fl & F_WATER) {
        float ph = s.seed * 37.0;
        p += tg * sin(t * .5 + ph) * len * .25;
        float life = .5 + .5 * sin(t * (.7 + .5 * hash1(s.seed * 9.1)) + ph * 5.0);
        alpha *= mix(.25, 1.0, smoothstep(.1, .6, life));
        wid *= mix(.7, 1.1, life);
    }
    if ((fl & F_CLIPY) && p.y < (U.waterPrm.w > .5 ? -.015 : -1e6)) return;
    if (U.misc.w > .5 && p.y < 0) return; // 倒影只画水面以上

    // 风：根部不动，梢部随风；风以波的形式扫过
    float3 wv = 0;
    if (s.wind > 0) {
        float2 wd = float2(U.wind.x, U.wind.y);
        float ph = dot(p.xz, wd) * .35 - t * U.wind.w;
        float g = sin(ph) * .5 + sin(ph * 2.3 + p.x * .7 + s.seed * 2) * .28 + sin(t * 3.1 + s.seed * 40) * .10 + .35;
        wv = float3(wd.x, -.18 * abs(g), wd.y) * g * U.wind.z * s.wind * sc;
    }
    float3 half_ = tg * len * .5;
    float3 a = p - half_, c = p + half_ + wv, b = p + n * s.bend * len + wv * .35;
    if (fl & F_LEAF && s.wind > 0) {
        a += wv * .8;
        b += wv * .5;
    }

    float3 rel = p - eye;
    float d = dot(rel, float3(U.fwd.xyz));
    if (d < .25) return;
    float f = U.fwd.w;
    float2 sp = float2(dot(rel, float3(U.right.xyz)), dot(rel, float3(U.up.xyz))) * f / d;
    float rad = (len + wid) * f / d;
    if (abs(sp.x) > U.res.x * .5 + rad || abs(sp.y) > U.res.y * .5 + rad) return;
    if (wid * f / d < .25) return;
    float3 V = -normalize(rel);
    float ndv = dot(n, V);
    if (!(fl & (F_TWOSIDED | F_NOLIGHT | F_GLOW | F_WATER)) && ndv < ((fl & F_EYE) ? .02 : -.28)) return;
    float rev = (fl & F_KEEP) ? 2.0 : appear(U, p, s.seed, s.bias * .3);
    if (rev <= 0) return;

    // 蜕变：灰色笔触按随机次序翘起、飘走
    float3 alb = float3(s.c) * float3(I.tint.xyz);
    if (I.prm.x > 0 && !(fl & F_EYE)) {
        float q = saturate(I.prm.x * 3.2 - hash1(s.seed * 311.7) * 2.2); // 每一笔只占总时长约三分之一，先后离开
        if (q > 0) {
            float k = q * q;
            if (hash1(s.seed * 97.3) > .07) {
                a += n * k * .10;
                b += n * k * .10;
                c += n * k * .10;
                len *= 1 - .6 * k;
                wid *= 1 - .75 * k;
                alpha *= 1 - smoothstep(.35, .95, q);
            }      // 多数笔触原地变细、消融
            else { // 少数像花瓣一样翻飞着离开
                float3 out = n * q * .30 + float3(U.wind.x * .7, .85, U.wind.y * .5) * k * 2.2;
                out += float3(sin(q * 9 + s.seed * 50), cos(q * 7 + s.seed * 31), sin(q * 8 + s.seed * 77)) * .20 * k;
                float3 mid = p + out;
                float an = q * 7 + s.seed * 40;
                tg = normalize(tg + n * sin(an) * 1.6 + cross(n, tg) * cos(an) * 1.2);
                len *= .55;
                wid = max(wid * 1.6, len * .38);
                a = mid - tg * len * .5;
                c = mid + tg * len * .5;
                b = mid;
                p = mid;
                alpha *= 1 - smoothstep(.70, 1.0, q);
                alb = mix(alb, float3(.95, .90, .93), k);
            }
            if (alpha < .01) return;
        }
    }

    if (fl & F_EYE) alpha *= smoothstep(.08, .26, ndv); // 转到侧面的那只眼睛渐隐，不留一道黑弧
    float3 col = alb;
    float fog = fogAmt(U, length(rel));
    if (!(fl & (F_NOLIGHT | F_GLOW | F_WATER | F_EYE))) {
        if ((fl & F_TWOSIDED) && ndv < 0 && !(fl & F_LEAF)) n = -n;
        float3 L = float3(U.sunDir.xyz);
        float ndl = dot(n, L);
        float wrap = (fl & F_FUR) ? .42 : ((fl & F_LEAF) ? .5 : .12);
        float dif = saturate((ndl + wrap) / (1 + wrap));
        dif = mix(dif, dif * dif * (3 - 2 * dif), .4);
        float3 T = normalize(abs(L.y) > .9 ? cross(L, float3(1, 0, 0)) : cross(L, float3(0, 1, 0))), B = cross(L, T);
        float3 o = p + n * (.03 * sc + .01);
        float vis = 0;
        int ns = int(U.misc.z);
        if (!(fl & F_NOSHADOW)) {
            if (ndl > -wrap - .1 || (fl & F_LEAF))
                for (int i = 0; i < ns; i++) {
                    float r1 = fract(s.seed * 17.3 + i * .61803), r2 = fract(s.seed * 91.7 + i * .7549);
                    float3 dir = normalize(L + (T * cos(r1 * 6.2832) + B * sin(r1 * 6.2832)) * sqrt(r2) * U.sunDir.w);
                    vis += traceShadow(tlas, o, dir, 80.0);
                }
            vis /= ns;
        } else
            vis = 1;
        // 环境光：半球光线，未遮挡取天空色，遮挡取被击中物体的反弹色
        float3 amb = 0;
        int na = (fl & F_NOSHADOW) ? 0 : int(U.misc.y);
        float3 tx = normalize(abs(n.y) > .9 ? cross(n, float3(1, 0, 0)) : cross(n, float3(0, 1, 0))), ty = cross(n, tx);
        for (int i = 0; i < na; i++) {
            float r1 = fract(s.seed * 53.1 + i * .7549), r2 = fract(s.seed * 23.9 + (i + .5) / na);
            float sr = sqrt(r2);
            float3 dir = tx * cos(r1 * 6.2832) * sr + ty * sin(r1 * 6.2832) * sr + n * sqrt(1 - r2);
            ray r;
            r.origin = o;
            r.direction = normalize(dir);
            r.min_distance = .02;
            r.max_distance = 14.0;
            intersector<triangle_data, instancing> it;
            it.assume_geometry_type(geometry_type::triangle);
            it.force_opacity(forced_opacity::opaque);
            auto h = it.intersect(r, tlas, 0xFF);
            if (h.type == intersection_type::none)
                amb += skyAmb(U, r.direction);
            else {
                float3 hc = float3(IN[h.instance_id].avg.xyz) * float3(IN[h.instance_id].tint.xyz);
                amb += hc * (float3(U.sunCol.xyz) * .30 + skyAmb(U, float3(0, 1, 0)) * .45) +
                       skyAmb(U, r.direction) * .10 * saturate(h.distance / 6);
            }
        }
        amb = na > 0 ? amb / na : skyAmb(U, n) * .9;
        amb *= U.misc.x;
        // 羽片很薄：背面透进天光和一点日光，不会被草地的反射染绿
        if (fl & F_FEATHER)
            amb = mix(amb, skyAmb(U, float3(0, 1, 0)) * U.misc.x * .85, .62 * saturate(.35 - n.y)) +
                  float3(U.sunCol.xyz) * .20 * saturate(-ndl);
        float3 sun = float3(U.sunCol.xyz);
        col = alb * (sun * dif * vis + amb);
        if (fl & F_LEAF) col += alb * float3(1.05, 1.15, .55) * sun * saturate(-ndl * .8 + .2) * vis * .55; // 叶片透光
        float back = saturate(dot(-V, L) * .5 + .5);
        float rim = pow(1 - saturate(abs(ndv)), 2.2);
        if (fl & F_FUR) col += (alb * .6 + .4) * sun * rim * back * back * max(vis, .15) * U.sunCol.w;
        if (fl & (F_FUR | F_GLOSS))
            col +=
                alb * mix(float3(U.skyHor.xyz), float3(U.skyMid.xyz), .45) * .34 * saturate(ndv * .8 + .2); // 正面补光，避免逆光时脸部发黑
        if (fl & F_GLOSS) {
            float3 H = normalize(L + V);
            col += sun * vis * pow(saturate(dot(n, H)), 40.0) * .8 + skyAmb(U, reflect(-V, n)) * .10;
        }
    }
    if (!(fl & (F_NOLIGHT | F_GLOW))) {
        if (!(fl & F_WATER)) col = mix(col, fogColor(U, -V), fog);
    } else
        fog = 0;

    uint k = atomic_fetch_add_explicit(&cnt.n, 1, memory_order_relaxed);
    if (k >= cap) return;
    device VStroke& o = O[k];
    o.a = a;
    o.b = b;
    o.c = c;
    o.wid = wid;
    o.seed = s.seed + I.phase;
    o.reveal = rev;
    float face = (fl & (F_LEAF | F_GLOW | F_NOLIGHT)) ? 1.0 : mix(.42, 1.0, saturate(abs(ndv) * 1.3));
    if ((fl & F_TWOSIDED) && !(fl & (F_LEAF | F_GLOW | F_NOLIGHT | F_FEATHER))) face = 1;
    if (!(fl & (F_DECAL | F_EYE))) o.wid = wid * face;
    o.side = normalize(cross(n, tg));
    o.col = col;
    o.alpha = alpha;
    o.brush = s.brush;
    o.flags = fl;
    o.fog = fog;
    o.extra = I.prm;
    if (fl & F_EYE) {
        float nl = saturate(dot(n, float3(U.sunDir.xyz)) * .7 + .3);
        o.col = mix(alb * (float3(U.sunCol.xyz) * nl * .75 + skyAmb(U, normalize(n + float3(0, .5, 0))) * U.misc.x * .85) * 1.4,
                    fogColor(U, -V), fog);
    }
    o.bias = max(s.bias * sc + len * .35, .04 * sc);
    o.depth = d;
    keys[k] = -(d - s.bias * sc * 1.0 - ((fl & F_WATER) ? -.4 : 0.0)); // 由远到近
}

// ---------- 底色：先铺一层暗色，填住笔触之间的缝 ----------
struct UV {
    float4 pos [[position]];
    float3 w, n, c;
    float inst [[flat]];
};

struct MV {
    pf3 p;
    pf3 n;
    pf3 c;
};

static float4 clipOf(constant GUni& U, float3 p, float push) {
    float3 r = p - float3(U.eye.xyz);
    float d = dot(r, float3(U.fwd.xyz)), f = U.fwd.w;
    float x = dot(r, float3(U.right.xyz)) * f / (U.res.x * .5), y = dot(r, float3(U.up.xyz)) * f / (U.res.y * .5);
    float dz = max(d - push, U.res.z * 1.01);
    return float4(x, y, U.res.z * d / dz, d);
}

vertex UV underV(uint v [[vertex_id]], constant GUni& U [[buffer(0)]], const device MV* M [[buffer(1)]], constant GInst& I [[buffer(2)]]) {
    UV o;
    o.w = xform(I, float3(M[v].p));
    o.n = xdir(I, float3(M[v].n));
    o.c = float3(M[v].c) * float3(I.tint.xyz);
    o.pos = clipOf(U, o.w, 0);
    o.inst = I.tint.w + ((I.flags & F_KEEP) ? 2.0 : 0.0);
    return o;
}

struct Out {
    float4 col [[color(0)]];
    float4 h [[color(1)]];
};

fragment Out underF(UV i [[stage_in]], constant GUni& U [[buffer(0)]]) {
    bool keep = i.inst >= 2.0;
    if ((keep ? i.inst - 2.0 : i.inst) < .5) discard_fragment();
    if (U.misc.w > .5 && i.w.y < 0) discard_fragment();
    if (!keep && appear(U, i.w, hash2(floor(i.w.xz * 3 + i.w.y)), .12) < .5) discard_fragment();
    float3 n = normalize(i.n), rel = i.w - float3(U.eye.xyz);
    float3 V = -normalize(rel);
    if (dot(n, V) < 0) n = -n;
    float3 c = i.c * (skyAmb(U, n) * U.misc.x * .45 + float3(U.sunCol.xyz) * saturate(dot(n, float3(U.sunDir.xyz))) * .30);
    c = mix(c, fogColor(U, -V), fogAmt(U, length(rel)));
    Out o;
    o.col = float4(c, 1);
    o.h = float4(.2, 0, 0, 1);
    return o;
}

// 水面底色
struct WV {
    float4 pos [[position]];
    float3 w;
};

vertex WV waterV(uint v [[vertex_id]], constant GUni& U [[buffer(0)]]) {
    float2 q = float2(v & 1, v >> 1) * 2 - 1;
    float R = 600;
    WV o;
    o.w = float3(U.eye.x + q.x * R, 0, U.eye.z + q.y * R);
    o.pos = clipOf(U, o.w, 0);
    o.pos.z = U.res.z;
    return o; // 平面有顶点在相机背后，深度必须取线性形式，否则近处会被裁掉露出池底
}

static float3 waterColor(constant GUni& U, texture2d<float> R, float2 px, float3 w, float jitter) {
    constexpr sampler sm(filter::linear, address::mirrored_repeat);
    float3 rel = w - float3(U.eye.xyz);
    float dist = length(rel);
    float3 V = -rel / dist;
    float2 s = waterSlope(U, w.xz) + jitter;
    float F = U.waterPrm.x + (1 - U.waterPrm.x) * pow(1 - saturate(V.y), 3.0);
    float k = U.waterPrm.y * U.fwd.w / (1 + dist * .35);
    float2 off = float2(dot(float3(s.x, 0, s.y), float3(U.right.xyz)) * .5, (s.y + s.x * .3) * 1.0) * k / float2(U.res.xy);
    float ol = length(off);
    off *= .030 * tanh(ol / .030) / max(ol, 1e-6); // 涟漪很陡时限制偏移，避免采到远处不相干的颜色
    float2 uv = px / float2(U.res.xy) + off;
    float3 refl = R.sample(sm, uv).rgb;
    float3 deep = float3(U.waterDeep.xyz) * (skyAmb(U, float3(0, 1, 0)) * U.misc.x + float3(U.sunCol.xyz) * .35);
    float3 c = mix(deep, refl, saturate(F));
    // 涟漪迎光面提亮
    float g = saturate(dot(s, normalize(float2(U.sunDir.x, U.sunDir.z) + 1e-4)) * 1.6);
    c += skyAmb(U, float3(0, .3, 0)) * g * .35;
    return mix(c, fogColor(U, -V), fogAmt(U, dist) * .75);
}

fragment Out waterF(WV i [[stage_in]], constant GUni& U [[buffer(0)]], texture2d<float> R [[texture(0)]]) {
    if (appear(U, i.w, hash2(floor(i.w.xz * 2)), .1) < .5) discard_fragment();
    Out o;
    o.col = float4(waterColor(U, R, i.pos.xy, i.w, 0), 1);
    o.h = float4(.2, 0, 0, 1);
    return o;
}

// ---------- 笔触绘制 ----------
struct SV {
    float4 pos [[position]];
    float2 uv;
    float3 w;
    float3 col [[flat]];
    float4 ex [[flat]];
    float alpha [[flat]], rev [[flat]], seed [[flat]], px [[flat]], fog [[flat]];
    uint brush [[flat]], fl [[flat]];
};

vertex SV strokeV(uint v [[vertex_id]], uint ii [[instance_id]], constant GUni& U [[buffer(0)]], const device VStroke* S [[buffer(1)]],
                  const device uint* idx [[buffer(2)]]) {
    const device VStroke& s = S[idx[ii]];
    SV o;
    float u = float(v >> 1) / 4.0, side = (v & 1) ? 1 : -1;
    float3 a = s.a, b = s.b, c = s.c;
    float3 P = mix(mix(a, b, u), mix(b, c, u), u);
    // 控制点让曲线真正经过 b
    P += (b - (a + c) * .5) * (2 * u * (1 - u));
    float3 tg = normalize(c - a + 1e-6);
    uint fl = s.flags;
    float3 rel = P - float3(U.eye.xyz);
    float d = max(.05, dot(rel, float3(U.fwd.xyz)));
    float ppu = U.fwd.w / d;
    float wp = s.wid * ppu;
    float amul = 1;
    float4 cp;
    if (fl & (F_DECAL | F_EYE)) {
        cp = clipOf(U, P + float3(s.side) * s.wid * .5 * side, s.bias);
    } else {
        float3 q0 = P - tg * s.wid * .1, q1 = P + tg * s.wid * .1;
        float u0 = max(0.0, u - .12), u1 = min(1.0, u + .12);
        q0 = mix(mix(a, b, u0), mix(b, c, u0), u0);
        q1 = mix(mix(a, b, u1), mix(b, c, u1), u1);
        float4 c0 = clipOf(U, q0, 0), c1 = clipOf(U, q1, 0);
        float2 dir = (c1.xy / max(c1.w, .05) - c0.xy / max(c0.w, .05)) * float2(U.res.xy) * .5;
        float dl = length(dir);
        dir = dl > 1e-3 ? dir / dl : float2(1, 0);
        float4 e0 = clipOf(U, a, 0), e1 = clipOf(U, c, 0);
        float pl = length((e1.xy / max(e1.w, .05) - e0.xy / max(e0.w, .05)) * float2(U.res.xy) * .5);
        float2 nr = float2(-dir.y, dir.x);
        if (fl & F_FEATHER) {
            float3 sd = s.side;
            float2 s2 = float2(dot(sd, float3(U.right.xyz)), dot(sd, float3(U.up.xyz)));
            float k = abs(dot(s2, nr));
            wp *= max(.35, k);
        }
        if (wp < 1.4) {
            amul = wp / 1.4;
            wp = 1.4;
        }
        cp = clipOf(U, P, s.bias);
        float ext = max(0.0, wp * .9 - pl) * (u - .5); // 正对镜头的笔触至少保持成一个圆点
        cp.xy += (nr * side * wp * .5 + dir * ext) / (float2(U.res.xy) * .5) * cp.w;
    }
    o.pos = cp;
    o.uv = float2(u, side * .5 + .5);
    o.w = P;
    o.col = s.col;
    o.ex = float4(s.extra);
    o.alpha = s.alpha * amul;
    o.rev = s.reveal;
    o.seed = s.seed;
    o.px = wp;
    o.brush = s.brush;
    o.fl = fl;
    o.fog = s.fog;
    return o;
}

// 眼睛：深色大虹膜、两处高光、上下眼睑，情绪用眼睑倾斜表达（mood 正为笑眼，负为难过，符号随左右眼翻转由 CPU 给出）
static float4 drawEye(float2 q, float4 ex, float3 lid, float seed, thread float& h) {
    float blink = ex.x, mood = ex.w;
    float r = length(q * float2(1.0, .96));
    float aa = max(fwidth(r) * 1.2, .004);
    float mask = 1 - smoothstep(1.0 - aa, 1.0, r);
    if (mask <= 0) return 0;
    float2 g = float2(ex.y, ex.z) * .20;
    float2 e = q - g;
    float ri = length(e);
    float3 white = mix(float3(.90, .86, .80), float3(.52, .50, .62), smoothstep(-.2, .9, q.y));
    float3 iris = mix(float3(.33, .15, .055), float3(.040, .018, .022), smoothstep(-.80, .25, e.y));
    iris += float3(.55, .29, .10) * pow(saturate(1 - length((e - float2(.05, -.50)) * float2(.8, 1.15)) / .52), 1.5); // 虹膜下缘的反光
    float st = vnoise(float2(atan2(e.y, e.x) * 9, ri * 3 + seed));
    iris *= .82 + .36 * st;
    float3 c = mix(iris, white, smoothstep(.86 - aa, .86 + aa, ri));
    c = mix(c, float3(.02, .012, .02), smoothstep(.10, .0, abs(ri - .84)) * .85);
    c = mix(float3(.006, .004, .010), c, smoothstep(.46, .58, ri));
    float2 hl = e * .75 + q * .25 - float2(-.26, .34);
    float hs = length(hl * float2(1.0, .85) + .035 * float2(sin(q.y * 9), 0));
    c = mix(c, float3(1.35, 1.32, 1.28), 1 - smoothstep(.235, .265 + aa, hs));
    c = mix(c, float3(.90, .95, 1.12), (1 - smoothstep(.09, .115 + aa, length(e * .8 + q * .2 - float2(.30, -.26)))) * .75);
    // 眼睑：mood>0 下眼睑上推成笑眼；mood<0 时上眼睑外侧下垂
    float side = sign(.5 - seed) * -q.x, outer = mood < 0 ? side : 0;
    float joy = smoothstep(.62, .78, mood) * smoothstep(.55, .95, blink);
    float sad = max(0.0, -mood);
    float top = mix(1.04, -.34, blink) - q.x * q.x * .26 * (1 - blink * 1.6) - sad * (.20 + .34 * outer) -
                side * 1.05 * blink * (1 - blink) * 2.0 + joy * (.42 - q.x * q.x * .95);
    float bot = mix(-1.10, -.44, blink) + max(0.0, mood) * .46 - q.x * q.x * .20 * (1 - blink * .4) + joy * (.34 - q.x * q.x * .75);
    float lt = smoothstep(top - aa * 1.5, top + aa * 1.5, q.y), lb = 1 - smoothstep(bot - aa * 1.5, bot + aa * 1.5, q.y);
    float3 lc = lid * (.80 + .24 * vnoise(float2(q.x * 14, q.y * 3 + seed * 9)));
    c = mix(c, lc, max(lt, lb));
    c *= mix(1.0, .62, (1 - smoothstep(.0, .30, top - q.y)) * (1 - lt)); // 上眼睑投影
    float line = 1 - smoothstep(.055, .12, abs(q.y - top));
    c = mix(c, float3(.030, .018, .030), line * .95 * step(top, 1.0));
    c = mix(c, float3(.030, .018, .030), smoothstep(.86, .95, r) * mix(.95, .04, max(lt, lb)));
    mask *= 1 - .96 * max(lt, lb) * smoothstep(.66, .98, r); // 眼睑边缘融进周围绒毛，不露出圆片
    h = .5 + .25 * (1 - smoothstep(.2, .28, hs));
    return float4(c * mask, mask);
}

fragment Out strokeF(SV i [[stage_in]], constant GUni& U [[buffer(0)]], texture2d_array<float> BR [[texture(0)]],
                     texture2d<float> RF [[texture(1)]]) {
    constexpr sampler sm(filter::linear, mip_filter::linear, address::clamp_to_edge, max_anisotropy(4));
    Out o;
    o.h = float4(0);
    if (i.fl & F_EYE) {
        float h;
        float4 e = drawEye(float2(i.uv.x * 2 - 1, i.uv.y * 2 - 1), i.ex, i.col, i.seed, h);
        e *= smoothstep(0.0, .5, i.rev) * i.alpha;
        e.rgb = mix(e.rgb, fogColor(U, normalize(i.w - float3(U.eye.xyz))) * e.a, i.fog);
        if (e.a < .01) discard_fragment();
        o.col = e;
        o.h = float4(h * e.a, 0, 0, e.a);
        return o;
    }
    float2 uv = i.uv;
    if (fract(i.seed * 7.77) > .5) uv.y = 1 - uv.y;
    float2 tx = BR.sample(sm, uv, i.brush).rg;
    float a = tx.r, h = tx.g;
    if (i.rev < 1) a *= 1 - smoothstep(i.rev - .04, i.rev + .04, i.uv.x);
    a *= i.alpha;
    if (a < .008) discard_fragment();
    float3 c = i.col;
    if (i.fl & F_GLOW) {
        o.col = float4(c * a, 0);
        return o;
    }
    if (i.fl & F_WATER) {
        float j = (fract(i.seed * 13.7) - .5) * .22;
        c = waterColor(U, RF, i.pos.xy, float3(i.w.x, 0, i.w.z), j) * (1 + (fract(i.seed * 5.3) - .5) * .20) * i.col;
        a *= .85;
    }
    // 同一笔里带出两种颜料，厚处偏亮、薄处偏饱和
    float k = (h - .5);
    c *= 1 + k * .34;
    c += c * float3(.10, .0, -.10) * (fract(i.seed * 3.1) - .5) * 1.2 + c * float3(-.03, .0, .07) * k;
    h = mix(h, .45, (i.fl & F_NOLIGHT) ? .80 : (i.fl & F_WATER) ? .60 : min(.8, i.fog * 1.3));
    o.col = float4(max(c, 0) * a, a);
    o.h = float4(h * a, 0, 0, a);
    return o;
}

// ---------- 背景与后期 ----------
struct FS {
    float4 pos [[position]];
    float2 uv;
};

vertex FS fsV(uint v [[vertex_id]]) {
    float2 q = float2((v << 1) & 2, v & 2);
    FS o;
    o.pos = float4(q * 2 - 1, 0, 1);
    o.uv = float2(q.x, 1 - q.y);
    return o;
}

static float paperTex(float2 p) {
    return fbm(p * .055) * .5 + fbm(p * .23 + 7) * .35 + vnoise(p * .9) * .15;
}

fragment Out backF(FS i [[stage_in]], constant GUni& U [[buffer(0)]], texture2d<float> P [[texture(0)]]) {
    constexpr sampler sm(filter::linear);
    Out o;
    o.h = float4(.1, 0, 0, 1);
    float3 c;
    float2 q = (i.uv - .5) * float2(U.res.xy);
    float3 d = normalize(float3(U.fwd.xyz) + (float3(U.right.xyz) * q.x - float3(U.up.xyz) * q.y) / U.fwd.w);
    c = skyAmb(U, d);
    if (U.paint.x < 9) { // 还没画到的地方露出画纸或上一幕；快画完时底层平滑过渡到新画面的天色，避免笔触缝隙里的旧画面突然消失
        float3 o0 = U.hasBack ? P.sample(sm, i.uv).rgb : float3(.90, .855, .775);
        c = mix(o0, c, smoothstep(1.25, 1.68, U.paint.x));
    }
    o.col = float4(c, 1);
    return o;
}

fragment float4 brightF(FS i [[stage_in]], texture2d<float> T [[texture(0)]]) {
    constexpr sampler sm(filter::linear, address::clamp_to_edge);
    float3 c = T.sample(sm, i.uv).rgb;
    return float4(max(c - .92, 0) * .9, 1);
}

fragment float4 blurF(FS i [[stage_in]], texture2d<float> T [[texture(0)]], constant float2& dir [[buffer(0)]]) {
    constexpr sampler sm(filter::linear, address::clamp_to_edge);
    float3 c = 0;
    float w = 0;
    for (int k = -9; k <= 9; k++) {
        float g = exp(-k * k / 32.0);
        c += T.sample(sm, i.uv + dir * k).rgb * g;
        w += g;
    }
    return float4(c / w, 1);
}

fragment float4 postF(FS i [[stage_in]], constant GUni& U [[buffer(0)]], texture2d<float> T [[texture(0)]],
                      texture2d<float> H [[texture(1)]], texture2d<float> B [[texture(2)]]) {
    constexpr sampler sm(filter::linear, address::clamp_to_edge);
    float2 px = 1.0 / float2(U.res.xy);
    float k = U.res.y / 1080.0;
    float3 c = T.sample(sm, i.uv).rgb;
    // 厚涂浮雕：用笔触厚度算出颜料表面的明暗
    float2 e = px * max(1.0, k * .8);
    float hx = H.sample(sm, i.uv + float2(e.x, 0)).r - H.sample(sm, i.uv - float2(e.x, 0)).r,
          hy = H.sample(sm, i.uv + float2(0, e.y)).r - H.sample(sm, i.uv - float2(0, e.y)).r;
    float rel = clamp((-hx * .7 - hy), -.6, .6) * U.post.z;
    c *= 1 + rel;
    c += max(rel, 0.0) * .035;
    c += B.sample(sm, i.uv).rgb * U.post.w;
    // 画布纹理
    float pp = paperTex(i.uv * float2(U.res.xy) / k);
    c *= 1 + (pp - .5) * U.post.y;
    c *= U.grade.x;
    float l = dot(c, float3(.2126, .7152, .0722));
    c = mix(float3(l), c, U.grade.y);
    c *= float3(1 + U.grade.z, 1, 1 - U.grade.z);
    c = c / (1 + max(c - .75, 0) * .55); // 高光柔和收敛
    float2 q = i.uv - .5;
    c *= 1 - dot(q, q) * U.post.x;
    c = saturate(c);
    c = select(1.055 * pow(c, 1 / 2.4) - .055, c * 12.92, c < .0031308);
    c = mix(c, c * c * (3 - 2 * c), U.grade.w);
    float n = hash2(i.pos.xy + fract(U.res.w) * 91.0) - .5;
    return float4(saturate(c + n / 170.0), 1);
}
