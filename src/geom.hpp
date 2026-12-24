// 几何与笔触建模：SDF 造型、网格提取、在表面铺笔触、程序化笔刷。
#pragma once
#include "shared.h"
#include <simd/simd.h>
#include <dispatch/dispatch.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>
typedef simd_float2 f2;
typedef simd_float3 f3;
typedef simd_float4 f4;
typedef simd_float4x4 m4;

static inline f3 V(float x, float y, float z) {
    return simd_make_float3(x, y, z);
}

static inline f3 V(float x) {
    return simd_make_float3(x, x, x);
}

static const float PI = 3.14159265f;

static inline float sat(float x) {
    return x < 0 ? 0 : x > 1 ? 1 : x;
}

static inline float sstep(float a, float b, float x) {
    x = sat((x - a) / (b - a));
    return x * x * (3 - 2 * x);
}

static inline float mixf(float a, float b, float t) {
    return a + (b - a) * t;
}

static inline f3 mixv(f3 a, f3 b, float t) {
    return a + (b - a) * t;
}

static inline f3 norm(f3 v) {
    float l = simd_length(v);
    return l > 1e-9f ? v / l : V(0, 1, 0);
}

struct Rng {
    uint64_t s;

    Rng(uint64_t x = 1) : s(x * 0x9E3779B97F4A7C15ull + 1234567) {}

    uint32_t u() {
        s ^= s << 13;
        s ^= s >> 7;
        s ^= s << 17;
        return uint32_t(s >> 20);
    }

    float f() { return (u() & 0xFFFFFF) / 16777216.0f; }

    float r(float a, float b) { return a + (b - a) * f(); }

    float g() { return (f() + f() + f() + f() - 2.f) * 1.0f; }
};

// ---------- 矩阵 ----------
static inline m4 mI() {
    return matrix_identity_float4x4;
}

static inline m4 mT(f3 t) {
    m4 m = mI();
    m.columns[3] = simd_make_float4(t, 1);
    return m;
}

static inline m4 mS(f3 s) {
    m4 m = mI();
    m.columns[0].x = s.x;
    m.columns[1].y = s.y;
    m.columns[2].z = s.z;
    return m;
}

static inline m4 mS(float s) {
    return mS(V(s));
}

static inline m4 mRx(float a) {
    m4 m = mI();
    float c = cosf(a), s = sinf(a);
    m.columns[1] = {0, c, s, 0};
    m.columns[2] = {0, -s, c, 0};
    return m;
}

static inline m4 mRy(float a) {
    m4 m = mI();
    float c = cosf(a), s = sinf(a);
    m.columns[0] = {c, 0, -s, 0};
    m.columns[2] = {s, 0, c, 0};
    return m;
}

static inline m4 mRz(float a) {
    m4 m = mI();
    float c = cosf(a), s = sinf(a);
    m.columns[0] = {c, s, 0, 0};
    m.columns[1] = {-s, c, 0, 0};
    return m;
}

static inline m4 operator*(m4 a, m4 b) {
    return simd_mul(a, b);
}

static inline f3 mp(const m4& m, f3 p) {
    f4 r = simd_mul(m, simd_make_float4(p, 1));
    return r.xyz;
}

static inline f3 mv(const m4& m, f3 p) {
    f4 r = simd_mul(m, simd_make_float4(p, 0));
    return r.xyz;
}

// 由 z 轴朝向与上方向构造姿态
static inline m4 mLook(f3 pos, f3 z, f3 up) {
    z = norm(z);
    f3 x = norm(simd_cross(up, z)), y = simd_cross(z, x);
    m4 m;
    m.columns[0] = simd_make_float4(x, 0);
    m.columns[1] = simd_make_float4(y, 0);
    m.columns[2] = simd_make_float4(z, 0);
    m.columns[3] = simd_make_float4(pos, 1);
    return m;
}

// ---------- 颜色（线性空间，抖动在 OKLab 中做，混色更像颜料） ----------
static inline float s2l(float c) {
    return c <= .04045f ? c / 12.92f : powf((c + .055f) / 1.055f, 2.4f);
}

static inline f3 hex(uint32_t h) {
    return V(s2l(((h >> 16) & 255) / 255.f), s2l(((h >> 8) & 255) / 255.f), s2l((h & 255) / 255.f));
}

static inline f3 toLab(f3 c) {
    float l = cbrtf(.4122214708f * c.x + .5363325363f * c.y + .0514459929f * c.z),
          m = cbrtf(.2119034982f * c.x + .6806995451f * c.y + .1073969566f * c.z),
          s = cbrtf(.0883024619f * c.x + .2817188376f * c.y + .6299787005f * c.z);
    return V(.2104542553f * l + .7936177850f * m - .0040720468f * s, 1.9779984951f * l - 2.4285922050f * m + .4505937099f * s,
             .0259040371f * l + .7827717662f * m - .8086757660f * s);
}

static inline f3 fromLab(f3 c) {
    float l = c.x + .3963377774f * c.y + .2158037573f * c.z, m = c.x - .1055613458f * c.y - .0638541728f * c.z,
          s = c.x - .0894841775f * c.y - 1.2914855480f * c.z;
    l = l * l * l;
    m = m * m * m;
    s = s * s * s;
    return simd_max(V(4.0767416621f * l - 3.3077115913f * m + .2309699292f * s, -1.2684380046f * l + 2.6097574011f * m - .3413193965f * s,
                      -.0041960863f * l - .7034186147f * m + 1.7076147010f * s),
                    V(0));
}

static inline f3 cmix(f3 a, f3 b, float t) {
    return fromLab(mixv(toLab(a), toLab(b), sat(t)));
}

static inline f3 jitter(f3 c, Rng& r, float val, float hue) {
    f3 L = toLab(c);
    L.x *= 1 + r.g() * val;
    float a = r.g() * hue, cs = cosf(a), sn = sinf(a);
    float ch = 1 + r.g() * val * .8f;
    return fromLab(V(L.x, (L.y * cs - L.z * sn) * ch + r.g() * hue * .012f, (L.y * sn + L.z * cs) * ch + r.g() * hue * .012f));
}

// ---------- 噪声 ----------
static inline float h3(int x, int y, int z) {
    uint32_t n = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2147483647u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return ((n ^ (n >> 16)) & 0xFFFFFF) / 16777216.f;
}

static inline float noise(f3 p) {
    int x = (int)floorf(p.x), y = (int)floorf(p.y), z = (int)floorf(p.z);
    f3 f = p - V(x, y, z);
    f = f * f * (3 - 2 * f);
    float r = 0;
    for (int i = 0; i < 8; i++) {
        int a = i & 1, b = (i >> 1) & 1, c = i >> 2;
        r += h3(x + a, y + b, z + c) * (a ? f.x : 1 - f.x) * (b ? f.y : 1 - f.y) * (c ? f.z : 1 - f.z);
    }
    return r;
}

static inline float fbm(f3 p, int o = 4) {
    float s = 0, a = .5f;
    for (int i = 0; i < o; i++) {
        s += a * noise(p);
        p = p * 2.03f + V(13.7f);
        a *= .5f;
    }
    return s;
}

// ---------- SDF ----------
typedef std::function<float(f3)> Sdf;

static inline float smin(float a, float b, float k) {
    float h = std::max(k - fabsf(a - b), 0.f) / k;
    return std::min(a, b) - h * h * k * .25f;
}

static inline float sdEll(f3 p, f3 r) {
    float k0 = simd_length(p / r), k1 = simd_length(p / (r * r));
    return k1 < 1e-6f ? -std::min(r.x, std::min(r.y, r.z)) : k0 * (k0 - 1) / k1;
}

static inline float sdCap(f3 p, f3 a, f3 b, float ra, float rb) {
    f3 pa = p - a, ba = b - a;
    float h = sat(simd_dot(pa, ba) / simd_dot(ba, ba));
    return simd_length(pa - ba * h) - mixf(ra, rb, h);
}

static inline float sdBox(f3 p, f3 b, float r) {
    f3 q = simd_abs(p) - b + V(r);
    return simd_length(simd_max(q, V(0))) + std::min(std::max(q.x, std::max(q.y, q.z)), 0.f) - r;
}

struct MeshV {
    pf3 p, n, c;
};

struct Mesh {
    std::vector<MeshV> v;
    std::vector<uint32_t> i;
};

typedef std::function<f3(f3, f3)> Fn3;
typedef std::function<float(f3, f3)> Fn1;

// 表面网（surface nets）提取网格，再沿梯度把顶点拉回真实表面
// 参数曲面：u 沿长度、a 绕截面一圈；喙这类轮廓要精确的部件用它，不用距离场
typedef std::function<f3(float, float)> Loft;

static Mesh loft(int nu, int nv, const Loft& f, const Fn3& col) {
    Mesh m;
    const float h = .004f;
    for (int i = 0; i <= nu; i++)
        for (int j = 0; j <= nv; j++) {
            float u = i / float(nu), a = j * 2 * PI / nv;
            f3 p = f(u, a), du = f(std::min(1.f, u + h), a) - f(std::max(0.f, u - h), a),
               da = f(std::min(u, .985f), a + .02f) - f(std::min(u, .985f), a - .02f), n = simd_cross(da, du);
            float ub = std::max(0.f, u - .15f);
            f3 c = (f(ub, 0) + f(ub, PI) + f(ub, PI / 2) + f(ub, PI * 1.5f)) * .25f;
            n = simd_length(n) < 1e-12f ? norm(p - c) : norm(n);
            if (simd_dot(n, p - c) < 0) n = -n;
            MeshV v;
            v.p = p;
            v.n = n;
            v.c = col(p, n);
            m.v.push_back(v);
        }
    for (int i = 0; i < nu; i++)
        for (int j = 0; j < nv; j++) {
            uint32_t a = i * (nv + 1) + j, b = a + nv + 1;
            for (uint32_t k : {a, a + 1, b, b, a + 1, b + 1}) m.i.push_back(k);
        }
    return m;
}

static inline float spow(float x, float e) {
    return x < 0 ? -powf(-x, e) : powf(x, e);
}

static Mesh meshSdf(const Sdf& f, f3 lo, f3 hi, float cell, Fn3 color) {
    int nx = (int)ceilf((hi.x - lo.x) / cell) + 1, ny = (int)ceilf((hi.y - lo.y) / cell) + 1, nz = (int)ceilf((hi.z - lo.z) / cell) + 1;
    std::vector<float> d(size_t(nx) * ny * nz);
    auto id = [&](int x, int y, int z) {
        return size_t(z) * ny * nx + size_t(y) * nx + x;
    };
    float* dp = d.data();
    dispatch_apply(nz, DISPATCH_APPLY_AUTO, ^(size_t z) {
      for (int y = 0; y < ny; y++)
          for (int x = 0; x < nx; x++) dp[z * ny * nx + size_t(y) * nx + x] = f(lo + V(x, y, z) * cell);
    });
    std::vector<int> vi(d.size(), -1);
    Mesh m;
    for (int z = 0; z + 1 < nz; z++)
        for (int y = 0; y + 1 < ny; y++)
            for (int x = 0; x + 1 < nx; x++) {
                float c[8];
                int mask = 0;
                for (int k = 0; k < 8; k++) {
                    c[k] = d[id(x + (k & 1), y + ((k >> 1) & 1), z + (k >> 2))];
                    if (c[k] < 0) mask |= 1 << k;
                }
                if (mask == 0 || mask == 255) continue;
                f3 s = V(0);
                int n = 0;
                for (int a = 0; a < 8; a++)
                    for (int ax = 0; ax < 3; ax++) {
                        int b = a | (1 << ax);
                        if (b == a) continue;
                        if ((c[a] < 0) == (c[b] < 0)) continue;
                        float t = c[a] / (c[a] - c[b]);
                        f3 pa = V(a & 1, (a >> 1) & 1, a >> 2), pb = V(b & 1, (b >> 1) & 1, b >> 2);
                        s += pa + (pb - pa) * t;
                        n++;
                    }
                vi[id(x, y, z)] = (int)m.v.size();
                MeshV v;
                v.p = lo + (V(x, y, z) + s / float(n)) * cell;
                m.v.push_back(v);
            }
    auto quad = [&](int a, int b, int c, int e, bool flip) {
        if (a < 0 || b < 0 || c < 0 || e < 0) return;
        if (flip) std::swap(b, e);
        for (int k : {a, b, c, a, c, e}) m.i.push_back(k);
    };
    for (int z = 1; z + 1 < nz; z++)
        for (int y = 1; y + 1 < ny; y++)
            for (int x = 1; x + 1 < nx; x++) {
                float a = d[id(x, y, z)];
                if ((a < 0) != (d[id(x + 1, y, z)] < 0))
                    quad(vi[id(x, y - 1, z - 1)], vi[id(x, y, z - 1)], vi[id(x, y, z)], vi[id(x, y - 1, z)], a >= 0);
                if ((a < 0) != (d[id(x, y + 1, z)] < 0))
                    quad(vi[id(x - 1, y, z - 1)], vi[id(x - 1, y, z)], vi[id(x, y, z)], vi[id(x, y, z - 1)], a >= 0);
                if ((a < 0) != (d[id(x, y, z + 1)] < 0))
                    quad(vi[id(x - 1, y - 1, z)], vi[id(x, y - 1, z)], vi[id(x, y, z)], vi[id(x - 1, y, z)], a >= 0);
            }
    MeshV* vp = m.v.data();
    dispatch_apply(m.v.size() / 256 + 1, DISPATCH_APPLY_AUTO, ^(size_t blk) {
      for (size_t k = blk * 256; k < std::min(m.v.size(), (blk + 1) * 256); k++) {
          f3 p = vp[k].p;
          float e = cell * .3f;
          f3 g = V(0);
          for (int it = 0; it < 3; it++) {
              g = V(f(p + V(e, 0, 0)) - f(p - V(e, 0, 0)), f(p + V(0, e, 0)) - f(p - V(0, e, 0)), f(p + V(0, 0, e)) - f(p - V(0, 0, e)));
              f3 n = norm(g);
              if (it < 2) {
                  float dd = f(p);
                  p -= n * std::clamp(dd, -cell, cell);
              }
              g = n;
          }
          vp[k].p = p;
          vp[k].n = g;
          vp[k].c = color ? color(p, g) : V(.5f);
      }
    });
    return m;
}

struct Part {
    Mesh m;
    std::vector<GStroke> s;
    f3 avg = V(.4f), ctr = V(0);
    float rad = 1;
    bool under = true, proxy = true; // GPU 偏移
    uint32_t s0 = 0, v0 = 0, i0 = 0;
    int blas = -1;
};

struct Brushing {
    int n = 1000;
    float len = .1f, wid = .03f;
    std::vector<int> br = {0};
    float lift = .15f, ang = .12f, clump = .55f, clumpF = 7, alpha = 1, val = .06f, hue = .10f, bias = 0, bend = 0, wind = 0, off = 0;
    uint flags = 0;
    Fn1 size, mask;
    Fn3 flow, color;
    uint64_t seed = 1;
};

static inline GStroke mk(f3 p, f3 n, f3 t, f3 c, float len, float wid, int br, uint fl, float seed) {
    GStroke s;
    s.p = p;
    s.n = n;
    s.t = norm(t);
    s.c = c;
    s.len = len;
    s.wid = wid;
    s.brush = br;
    s.flags = fl;
    s.seed = seed;
    s.bias = 0;
    s.bend = 0;
    s.wind = 0;
    return s;
}

// 在网格表面按面积分层取点铺笔触
static void paint(Part& P, const Mesh& m, const Brushing& S) {
    size_t nt = m.i.size() / 3;
    if (!nt || S.n <= 0) return;
    std::vector<double> cdf(nt);
    double A = 0;
    for (size_t k = 0; k < nt; k++) {
        f3 a = m.v[m.i[k * 3]].p, b = m.v[m.i[k * 3 + 1]].p, c = m.v[m.i[k * 3 + 2]].p;
        A += simd_length(simd_cross(b - a, c - a));
        cdf[k] = A;
    }
    size_t base = P.s.size();
    P.s.resize(base + S.n);
    GStroke* out = P.s.data() + base;
    int blk = 512;
    const Mesh* mp_ = &m;
    const Brushing* SP = &S;
    const double* cd = cdf.data();
    dispatch_apply((S.n + blk - 1) / blk, DISPATCH_APPLY_AUTO, ^(size_t bi) {
      Rng r(SP->seed * 7919 + bi * 31 + 5);
      for (int k = int(bi) * blk; k < std::min(SP->n, int(bi + 1) * blk); k++) {
          GStroke& o = out[k];
          o.len = 0;
          double u = (k + r.f()) / SP->n * A;
          size_t t = std::lower_bound(cd, cd + nt, u) - cd;
          if (t >= nt) t = nt - 1;
          const MeshV &a = mp_->v[mp_->i[t * 3]], &b = mp_->v[mp_->i[t * 3 + 1]], &c = mp_->v[mp_->i[t * 3 + 2]];
          float s1 = sqrtf(r.f()), s2 = r.f();
          float w0 = 1 - s1, w1 = s1 * (1 - s2), w2 = s1 * s2;
          f3 p = f3(a.p) * w0 + f3(b.p) * w1 + f3(c.p) * w2, n = norm(f3(a.n) * w0 + f3(b.n) * w1 + f3(c.n) * w2);
          if (SP->mask && r.f() > SP->mask(p, n)) continue;
          f3 fl = SP->flow ? SP->flow(p, n) : V(0, -1, 0);
          fl -= n * simd_dot(fl, n);
          fl = simd_length(fl) < 1e-4f ? norm(simd_cross(n, V(.3f, .8f, .5f))) : norm(fl);
          f3 bt = simd_cross(n, fl);
          float an = r.g() * SP->ang + (noise(p * SP->clumpF + V(3.1f)) - .5f) * 2.f * SP->clump +
                     (noise(p * SP->clumpF * 2.7f) - .5f) * SP->clump;
          fl = fl * cosf(an) + bt * sinf(an);
          f3 dir = norm(fl + n * SP->lift * r.r(.5f, 1.4f));
          float sz = (SP->size ? SP->size(p, n) : 1) * r.r(.72f, 1.25f);
          f3 col = SP->color ? SP->color(p, n) : f3(a.c);
          col = jitter(col, r, SP->val, SP->hue);
          o = mk(p + n * SP->off + dir * SP->len * sz * .32f, n, dir, col, SP->len * sz, SP->wid * sz * r.r(.8f, 1.2f),
                 SP->br[r.u() % SP->br.size()], SP->flags, r.f());
          o.bias = SP->bias + r.r(0, .03f);
          o.bend = SP->bend * r.r(.5f, 1.3f);
          o.wind = SP->wind;
      }
    });
    P.s.erase(std::remove_if(P.s.begin() + base, P.s.end(), [](const GStroke& s) { return s.len <= 0; }), P.s.end());
}

static void finish(Part& P) { // 统计包围球与平均色
    f3 lo = V(1e9f), hi = V(-1e9f), c = V(0);
    for (auto& v : P.m.v) {
        lo = simd_min(lo, f3(v.p));
        hi = simd_max(hi, f3(v.p));
    }
    for (auto& s : P.s) {
        lo = simd_min(lo, f3(s.p));
        hi = simd_max(hi, f3(s.p));
        c += f3(s.c);
    }
    if (!P.s.empty()) P.avg = c / float(P.s.size());
    P.ctr = (lo + hi) * .5f;
    P.rad = simd_length(hi - lo) * .5f;
    for (auto& s : P.s) P.rad = std::max(P.rad, simd_length(f3(s.p) - P.ctr) + s.len);
}

static void append(Mesh& a, const Mesh& b) {
    uint32_t o = (uint32_t)a.v.size();
    a.v.insert(a.v.end(), b.v.begin(), b.v.end());
    for (auto k : b.i) a.i.push_back(k + o);
}

static Mesh sphereMesh(f3 c, f3 r, int nu, int nv, f3 col) {
    Mesh m;
    for (int j = 0; j <= nv; j++)
        for (int i = 0; i <= nu; i++) {
            float a = i * 2 * PI / nu, b = j * PI / nv;
            f3 d = V(sinf(b) * cosf(a), cosf(b), sinf(b) * sinf(a));
            MeshV v;
            v.p = c + d * r;
            v.n = norm(d / r);
            v.c = col;
            m.v.push_back(v);
        }
    for (int j = 0; j < nv; j++)
        for (int i = 0; i < nu; i++) {
            uint32_t a = j * (nu + 1) + i, b = a + nu + 1;
            for (uint32_t k : {a, a + 1, b, b, a + 1, b + 1}) m.i.push_back(k);
        }
    return m;
}

// ---------- 程序化笔刷：R 覆盖度，G 颜料厚度 ----------
enum {
    B_FLAT,
    B_STREAK,
    B_DRY,
    B_CHUNK,
    B_DAB,
    B_BLOB,
    B_LEAF,
    B_FUR,
    B_BLADE,
    B_FEATHER,
    B_PETAL,
    B_LINE,
    B_GLOW,
    B_SPARK,
    B_WISP,
    B_SPLAT,
    B_COUNT
};

static const int BW = 512, BH = 128;

static void makeBrush(int id, uint8_t* out) {
    Rng r(id * 97 + 11);
    float ox = r.f() * 100;
    std::vector<float> load(BH), st(BH), en(BH);
    for (int y = 0; y < BH; y++) {
        float v = y / float(BH);
        load[y] = noise(V(ox, v * 34, 0)) * .6f + noise(V(ox, v * 80, 3)) * .4f;
        st[y] = .02f + .07f * noise(V(ox + 5, v * 16, 1)) + .03f * noise(V(ox, v * 60, 2));
        en[y] = .98f - .16f * noise(V(ox + 9, v * 13, 4)) - .08f * noise(V(ox, v * 55, 7));
    }
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) {
            float u = (x + .5f) / BW, v = (y + .5f) / BH, c = fabsf(v - .5f) * 2, a = 0, h = .5f, L = load[y];
            float w1 = noise(V(u * 9 + ox, v * 3, 2)), fine = noise(V(u * 14 + ox, v * 90, 5)), rag = noise(V(u * 26 + ox, v * 26, 8));
            auto bristle = [&](float dry, float edge) {
                float e = 1 - sstep(edge - .10f, edge, c + (w1 - .5f) * .16f);
                float al = sstep(st[y] - .015f, st[y] + .02f, u) * (1 - sstep(en[y] - .05f, en[y] + .015f, u)) * e;
                float gap = sstep(dry * (.35f + .85f * u) - .12f, dry * (.35f + .85f * u) + .10f, fine * .55f + L * .55f);
                a = al * mixf(1, gap, sat(dry * 1.9f));
                h = .32f + .5f * L + .22f * (fine - .5f) + .22f * sstep(.55f, .85f, c) * e - .18f * u;
            };
            switch (id) {
            case B_FLAT:
                bristle(.18f, .94f);
                break;
            case B_STREAK:
                bristle(.42f, .92f);
                break;
            case B_DRY:
                bristle(.62f, .95f);
                break;
            case B_CHUNK:
                bristle(.10f, .97f);
                h += .12f * (rag - .5f);
                break;
            case B_DAB: {
                float d = powf(powf(fabsf(u - .5f) * 2, 2.6f) + powf(c, 2.4f), .42f) + (w1 - .5f) * .22f + (rag - .5f) * .08f;
                a = 1 - sstep(.80f, .93f, d);
                h = .40f + .35f * L + .30f * sstep(.45f, .85f, d) + (fine - .5f) * .2f;
                break;
            }
            case B_BLOB: {
                float d = sqrtf(powf((u - .5f) * 2, 2) + c * c) + (w1 - .5f) * .5f + (rag - .5f) * .35f;
                a = 1 - sstep(.35f, .95f, d);
                h = .5f + .3f * (rag - .5f);
                break;
            }
            case B_LEAF: {
                float wd = sinf(PI * powf(u, .8f)) * .92f;
                a = 1 - sstep(wd - .07f, wd + .02f, c + (rag - .5f) * .12f);
                a *= sstep(.0f, .05f, u);
                h = .42f + .3f * L - .25f * (1 - sstep(0, .07f, c)) + .12f * u;
                break;
            }
            case B_FUR: {
                float wd = powf(1 - u, .55f) * (.55f + .45f * sstep(0, .22f, u));
                a = (1 - sstep(wd - .16f, wd + .03f, c + (rag - .5f) * .2f)) * sstep(0, .14f, u);
                a *= sstep(.16f, .42f, fine * .5f + L * .6f + (1 - u) * .22f);
                h = .30f + .55f * L;
                break;
            }
            case B_BLADE: {
                float wd = powf(1 - u, .62f) * .95f;
                a = 1 - sstep(wd - .08f, wd + .02f, c);
                h = .4f + .3f * L + .2f * (v > .5f);
                break;
            }
            case B_FEATHER: {
                float wd = powf(sat(1 - u), .34f) * (.62f + .38f * sstep(0, .35f, u)) * .95f;
                a = (1 - sstep(wd - .05f, wd + .02f, c + (rag - .5f) * .07f)) * sstep(0, .03f, u);
                float barb = noise(V(u * 46 - c * 13, v > .5f ? 3 : 9, 1));
                h = .42f + .22f * barb + .30f * (1 - sstep(.0f, .06f, c)) + .10f * sstep(.6f, .9f, c);
                break;
            }
            case B_PETAL: {
                float wd = sinf(PI * powf(u, 1.5f) * .96f + .05f);
                wd = powf(std::max(0.f, wd), .6f) * .95f;
                a = 1 - sstep(wd - .08f, wd + .02f, c + (w1 - .5f) * .1f);
                h = .4f + .35f * L + .15f * u;
                break;
            }
            case B_LINE: {
                a = (1 - sstep(.5f, .9f, c + (w1 - .5f) * .4f)) * sstep(0, .04f, u) * (1 - sstep(.9f, 1.f, u));
                h = .5f;
                break;
            }
            case B_GLOW: {
                float d = sqrtf(powf((u - .5f) * 2, 2) + c * c);
                a = powf(sat(1 - d), 2.4f);
                h = 0;
                break;
            }
            case B_SPARK: {
                float X = fabsf(u - .5f) * 2;
                a = sat(powf(sat(1 - X), 3) * (1 - sstep(0, .30f * powf(sat(1 - X), 2) + .02f, c)) +
                        powf(sat(1 - sqrtf(X * X + c * c) * 2.2f), 2));
                h = 0;
                break;
            }
            case B_WISP: {
                bristle(.55f, .90f);
                a *= .75f * sstep(0, .25f, u) * (1 - sstep(.6f, 1.f, u)) + .1f * a;
                break;
            }
            case B_SPLAT: {
                float d = sqrtf(powf((u - .5f) * 2, 2) + c * c), an = atan2f((v - .5f), (u - .5f));
                a = 1 - sstep(.55f, .65f, d + .25f * (noise(V(cosf(an) * 2 + 3, sinf(an) * 2, 1)) - .5f));
                h = .5f + .3f * d;
                break;
            }
            }
            out[(y * BW + x) * 2] = uint8_t(sat(a) * 255 + .5f);
            out[(y * BW + x) * 2 + 1] = uint8_t(sat(h) * 255 + .5f);
        }
}
