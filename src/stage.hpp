// 布景：四季池塘、光照预设、动画小工具。
#pragma once
#include "world.hpp"
#include <map>

// ---------- 动画工具 ----------
static float ease(float a, float b, float t) {
    return sstep(a, b, t);
}

static float easeOut(float a, float b, float t) {
    float x = sat((t - a) / (b - a));
    return 1 - powf(1 - x, 3);
}

static float backOut(float a, float b, float t) {
    float x = sat((t - a) / (b - a)) - 1;
    return 1 + 2.4f * x * x * x + 1.4f * x * x;
}

static float pulse(float a, float b, float c, float d, float t) {
    return ease(a, b, t) * (1 - ease(c, d, t));
}

static float key(float t, std::initializer_list<f2> k) {
    auto it = k.begin();
    if (t <= it->x) return it->y;
    f2 p = *it;
    for (++it; it != k.end(); ++it) {
        if (t < it->x) return mixf(p.y, it->y, sstep(p.x, it->x, t));
        p = *it;
    }
    return p.y;
}

static f3 key3(float t, std::initializer_list<std::pair<float, f3>> k) {
    auto it = k.begin();
    if (t <= it->first) return it->second;
    auto p = *it;
    for (++it; it != k.end(); ++it) {
        if (t < it->first) return mixv(p.second, it->second, sstep(p.first, it->first, t));
        p = *it;
    }
    return p.second;
}

static float blinkAt(float t, float seed, float every = 3.1f) {
    float x = t + seed * 7.3f;
    float k = floorf(x / every);
    float off = h3((int)k, (int)(seed * 100), 3) * (every - .5f);
    float u = x - k * every - off;
    return u < 0 || u > .26f ? 0 : sinf(u / .26f * PI) > .0f ? powf(sinf(u / .26f * PI), .6f) : 0;
}

static float wob(float t, float f, float s) {
    return sinf(t * f + s) * .6f + sinf(t * f * 1.7f + s * 2.3f) * .4f;
}

// ---------- 光照预设 ----------
struct Light {
    f3 sunDir, sunCol, top, mid, hor, ground, fog, deep;
    float sunSize = .06f, rim = 1, amb = 1, fogD = .0065f, fogS = 14, fogMax = .72f, fogSun = .5f, waterF = .42f, bloom = .55f,
          expo = 1.04f, satu = 1.16f, warm = .012f, contrast = .36f;
    SkyOpt sky;
};

static void apply(Frame& F, const Light& L) {
    F.sunDir = norm(L.sunDir);
    F.sunCol = L.sunCol;
    F.sunSize = L.sunSize;
    F.rim = L.rim;
    F.ambK = L.amb;
    F.skyTop = L.top;
    F.skyMid = L.mid;
    F.skyHor = L.hor;
    F.ground = L.ground;
    F.fogCol = L.fog;
    F.fogD = L.fogD;
    F.fogS = L.fogS;
    F.fogMax = L.fogMax;
    F.fogSun = L.fogSun;
    F.waterDeep = L.deep;
    F.waterF = L.waterF;
    F.bloom = L.bloom;
    F.expo = L.expo;
    F.satu = L.satu;
    F.warm = L.warm;
    F.contrast = L.contrast;
}

static Light lSummer(f3 sun = V(-.55f, .44f, -.55f)) {
    Light L;
    L.sunDir = sun;
    L.sunCol = V(1.42f, 1.12f, .70f);
    L.top = V(.30f, .46f, .80f);
    L.mid = V(.50f, .66f, .82f);
    L.hor = V(.92f, .84f, .60f);
    L.ground = V(.17f, .24f, .10f);
    L.fog = V(.86f, .88f, .66f);
    L.deep = V(.10f, .27f, .20f);
    L.amb = .92f;
    L.sky.top = hex(0x3F8FD0);
    L.sky.mid = hex(0x8CCBE0);
    L.sky.hor = hex(0xFFE9A8);
    L.sky.glow = V(.55f, .36f, .10f);
    L.sky.glowDir = sun;
    L.sky.cloudL = hex(0xFFF7E2);
    L.sky.cloudD = hex(0xA9B6E4);
    L.sky.cover = .30f;
    return L;
}

static Light lSunset() {
    Light L;
    L.sunDir = V(.25f, .16f, -.95f);
    L.sunCol = V(1.52f, .84f, .50f);
    L.top = V(.34f, .30f, .62f);
    L.mid = V(.72f, .46f, .58f);
    L.hor = V(1.15f, .62f, .30f);
    L.ground = V(.26f, .15f, .10f);
    L.fog = V(.98f, .56f, .38f);
    L.deep = V(.20f, .13f, .26f);
    L.fogD = .009f;
    L.amb = .85f;
    L.rim = 1.5f;
    L.waterF = .6f;
    L.sky.top = hex(0x5A4C93);
    L.sky.mid = hex(0xD98BA0);
    L.sky.hor = hex(0xFFB45A);
    L.sky.glow = V(1.0f, .42f, .08f);
    L.sky.glowDir = L.sunDir;
    L.sky.glowP = 14;
    L.sky.cloudL = hex(0xFFC08A);
    L.sky.cloudD = hex(0x7D5F9C);
    L.sky.cover = .55f;
    L.bloom = .8f;
    return L;
}

static Light lNight() {
    Light L;
    L.sunDir = V(.30f, .50f, -.80f);
    L.sunCol = V(.52f, .64f, .92f);
    L.top = V(.045f, .085f, .24f);
    L.mid = V(.075f, .14f, .32f);
    L.hor = V(.13f, .24f, .40f);
    L.ground = V(.03f, .06f, .07f);
    L.fog = V(.09f, .18f, .32f);
    L.deep = V(.03f, .08f, .16f);
    L.fogD = .013f;
    L.amb = 1.05f;
    L.rim = 2.0f;
    L.sunSize = .03f;
    L.waterF = .6f;
    L.sky.top = hex(0x16245C);
    L.sky.mid = hex(0x274B8C);
    L.sky.hor = hex(0x4C7FA8);
    L.sky.glow = V(.18f, .20f, .20f);
    L.sky.glowDir = L.sunDir;
    L.sky.glowP = 20;
    L.sky.cloudL = hex(0x8FA8D0);
    L.sky.cloudD = hex(0x2C3F78);
    L.sky.cover = .42f;
    L.sky.stars = 1;
    L.bloom = 1.1f;
    L.fogSun = .1f;
    L.contrast = .25f;
    L.expo = 1.15f;
    return L;
}

static Light lRain() {
    Light L;
    L.sunDir = V(-.3f, .85f, .2f);
    L.sunCol = V(.42f, .46f, .50f);
    L.sunSize = .5f;
    L.top = V(.40f, .48f, .60f);
    L.mid = V(.46f, .54f, .62f);
    L.hor = V(.56f, .62f, .64f);
    L.ground = V(.10f, .15f, .12f);
    L.fog = V(.48f, .57f, .60f);
    L.deep = V(.12f, .20f, .22f);
    L.fogD = .035f;
    L.fogS = 5;
    L.fogMax = .88f;
    L.amb = 1.0f;
    L.rim = .6f;
    L.sky.top = hex(0x7C90A8);
    L.sky.mid = hex(0x9DB0BC);
    L.sky.hor = hex(0xBFCDCE);
    L.sky.cloudL = hex(0xB8C4CC);
    L.sky.cloudD = hex(0x74869C);
    L.sky.cover = .7f;
    L.contrast = .2f;
    return L;
}

static Light lWinter() {
    Light L;
    L.sunDir = V(-.62f, .26f, -.50f);
    L.sunCol = V(1.20f, .84f, .70f);
    L.top = V(.40f, .52f, .92f);
    L.mid = V(.58f, .62f, .90f);
    L.hor = V(.98f, .78f, .80f);
    L.ground = V(.42f, .46f, .66f);
    L.fog = V(.84f, .80f, .92f);
    L.deep = V(.34f, .46f, .66f);
    L.fogD = .009f;
    L.fogMax = .8f;
    L.amb = .78f;
    L.rim = 1.2f;
    L.waterF = .5f;
    L.sky.top = hex(0x7FA0DC);
    L.sky.mid = hex(0xC3C4EA);
    L.sky.hor = hex(0xFFD3C8);
    L.sky.glow = V(.40f, .20f, .10f);
    L.sky.glowDir = L.sunDir;
    L.sky.cloudL = hex(0xFFE6E0);
    L.sky.cloudD = hex(0xA0A6D8);
    L.sky.cover = .55f;
    L.satu = 1.02f;
    return L;
}

static Light lSpring(f3 sun = V(-.60f, .48f, -.45f)) {
    Light L;
    L.sunDir = sun;
    L.sunCol = V(1.38f, 1.10f, .86f);
    L.top = V(.40f, .48f, .88f);
    L.mid = V(.64f, .64f, .88f);
    L.hor = V(1.0f, .82f, .78f);
    L.ground = V(.20f, .24f, .14f);
    L.fog = V(.96f, .84f, .86f);
    L.deep = V(.16f, .26f, .38f);
    L.amb = .86f;
    L.fogD = .0065f;
    L.expo = .98f;
    L.satu = 1.24f;
    L.contrast = .42f;
    L.sky.top = hex(0x88B4EA);
    L.sky.mid = hex(0xCFDBF4);
    L.sky.hor = hex(0xFFE3DA);
    L.sky.glow = V(.50f, .30f, .20f);
    L.sky.glowDir = sun;
    L.sky.cloudL = hex(0xFFFAF2);
    L.sky.cloudD = hex(0xC6C2EA);
    L.sky.cover = .50f;
    L.waterF = .46f;
    return L;
}

static Light mixL(const Light& a, const Light& b, float t) {
    Light r = a;
    auto m = [&](f3 Light::* p) {
        r.*p = mixv(a.*p, b.*p, t);
    };
    for (auto p : {&Light::sunDir, &Light::sunCol, &Light::top, &Light::mid, &Light::hor, &Light::ground, &Light::fog, &Light::deep}) m(p);
    for (auto p : {&Light::sunSize, &Light::rim, &Light::amb, &Light::fogD, &Light::fogS, &Light::fogMax, &Light::fogSun, &Light::waterF,
                   &Light::bloom, &Light::expo, &Light::satu, &Light::warm, &Light::contrast})
        r.*p = mixf(a.*p, b.*p, t);
    return r;
}

// ---------- 四季池塘 ----------
enum Season { SUMMER, AUTUMN, WINTER, SPRING };

struct PalSet {
    Pal grass, leaf, leaf2, reed, lilyc, ridge;
    f3 root, earth, g1, g2, sand, cat;
};

static PalSet palette(int s) {
    PalSet p;
    p.cat = hex(0x7A3E22);
    p.sand = hex(0xC2A66E);
    p.earth = hex(0x8A6B45);
    if (s == SUMMER) {
        p.grass = {hex(0x93C23A), hex(0x6FA035), hex(0xC9DC5A), hex(0x4E8A3A), hex(0x7FB848)};
        p.root = hex(0x28543A);
        p.leaf = {hex(0x2F6B46), hex(0x6FA83C), hex(0xA6CC4A), hex(0xD6E070), hex(0x4F8F45)};
        p.leaf2 = {hex(0x3A7A5A), hex(0x86B84E), hex(0xC4DC78), hex(0x5E9C5C)};
        p.reed = {hex(0x8CB43C), hex(0xC8CE5A), hex(0x5E9440), hex(0xE0D070)};
        p.g1 = hex(0x86AE3C);
        p.g2 = hex(0x4E8240);
        p.lilyc = {hex(0x4F8F45), hex(0x7DB34E), hex(0x3D7A4A), hex(0xA8CC5C)};
        p.ridge = {hex(0x5E8F78), hex(0x86B07A), hex(0xB4CC86), hex(0x6FA08C)};
    }
    if (s == AUTUMN) {
        p.grass = {hex(0xD9A441), hex(0xB87F32), hex(0xE8C766), hex(0x8E7A3A), hex(0xC96A2E)};
        p.root = hex(0x5A3A2E);
        p.leaf = {hex(0x8A3A2A), hex(0xE07B28), hex(0xF5A832), hex(0xFFD060), hex(0xC8502A)};
        p.leaf2 = {hex(0x9A5A2A), hex(0xF0B03A), hex(0xFFDC78), hex(0xD98A2E)};
        p.reed = {hex(0xC99A4A), hex(0xE8C878), hex(0x9A6E38)};
        p.g1 = hex(0xC08A3C);
        p.g2 = hex(0x8A6A3A);
        p.lilyc = {hex(0x8A7A3A), hex(0xB88A3C), hex(0x9A5A34)};
        p.ridge = {hex(0x9A5E62), hex(0xD98A4A), hex(0xF0B060), hex(0xB06A5A)};
    }
    if (s == WINTER) {
        p.grass = {hex(0xC9B490), hex(0xA89078), hex(0xE8DCC8)};
        p.root = hex(0x9A94B4);
        p.leaf = p.leaf2 = {hex(0xDDE4F4)};
        p.reed = {hex(0xB89A6E), hex(0xD8C49A), hex(0x8E745A)};
        p.g1 = hex(0xF2F4FB);
        p.g2 = hex(0xDCE2F4);
        p.sand = hex(0xE6EAF6);
        p.earth = hex(0xD0D6EC);
        p.lilyc = {hex(0xC8D4EC)};
        p.ridge = {hex(0x9AA0C8), hex(0xC0C4E0), hex(0xE4E4F2), hex(0xB4A8C8)};
    }
    if (s == SPRING) {
        p.grass = {hex(0xA6D05A), hex(0x7DB850), hex(0xD4E47A), hex(0x5E9E50)};
        p.root = hex(0x3A6A4A);
        p.leaf = {hex(0xD88AA8), hex(0xF7B8CC), hex(0xFFD9E2), hex(0xFFF1F2), hex(0xF09CBC)};
        p.leaf2 = {hex(0x6FAE5A), hex(0xA8D46A), hex(0xD8EC94), hex(0x8CC468)};
        p.reed = {hex(0x9CC858), hex(0xCBDC78), hex(0x6FA850)};
        p.g1 = hex(0x9CC858);
        p.g2 = hex(0x66A050);
        p.lilyc = {hex(0x6FAE5A), hex(0x9CCB68), hex(0x4F9058)};
        p.ridge = {hex(0x9A9CCB), hex(0xD8A8C4), hex(0xF4CCD8), hex(0xA8C49A)};
    }
    return p;
}

// 池塘边界：正值为岸上，负值为水中
static int gShore = 0; // 0 池塘 1 直岸(z>0 为岸) 2 全陆地 3 小溪

static float shore(float x, float z) {
    if (gShore == 1) return z * 1.0f + .5f * (noise(V(x * .5f, 3, z * .2f)) - .5f);
    if (gShore == 2) return 6 + .1f * fabsf(z);
    if (gShore == 4 && z > 11)
        return std::min(fabsf(x - 3.4f * sinf(z * .17f) * sat((z - 12) * .12f)) - 1.6f,
                        sqrtf(x * x / 2.1f + z * z) - 13 + 1.5f * (noise(V(x * .35f, 0, z * .35f)) - .5f));
    if (gShore == 3) return fabsf(x - 5.2f + .8f * sinf(z * .35f)) - 1.5f;
    float a = atan2f(x, z);
    return sqrtf(x * x / 2.1f + z * z) - 13 - 1.5f * sinf(a * 3 + .7f) - .8f * sinf(a * 5 + 2) -
           1.2f * (noise(V(x * .35f, 0, z * .35f)) - .5f);
}

static float pondH(float x, float z) {
    float b = shore(x, z);
    if (b < 0) return std::max(b * .22f, -1.4f) - .02f;
    float far = std::max(0.f, b - 9);
    return .55f * (1 - expf(-b * .30f)) + .25f * (noise(V(x * .3f, 5, z * .3f)) - .5f) * sat(b * .5f) + far * .05f +
           sat(far / 30) * 5 * fbm(V(x * .05f, 1, z * .05f));
}

struct Lane {
    f2 a, b;
    float ra, rb;
}; // 主体到镜头之间的通道：花不长，草压低

struct Stage {
    std::vector<Lane> lanes;

    float lane(float x, float z) {
        float m = 1;
        for (auto& l : lanes) {
            f2 d = l.b - l.a, p = f2{x, z} - l.a;
            float u = sat(simd_dot(p, d) / simd_dot(d, d));
            m = std::min(m, sstep(.75f, 1.15f, simd_length(p - d * u) / mixf(l.ra, l.rb, u)));
        }
        return m;
    }

    Engine& E;
    PalSet pal;
    int season;
    f2 cam;
    std::vector<int> grassP, reedP, treeP, tree2P, farP, flowP, lilyP;
    int lotusP = -1;
    Rng r{77};

    Stage(Engine& e, int s, f2 c) : E(e), pal(palette(s)), season(s), cam(c) {}

    void sky(const Light& L) { E.place(E.add(skyDome(L.sky)), mI(), V(1), false); }

    void ground(Hf h, bool path = false, int n = 170000) {
        PalSet p = pal;
        int s = season;
        Cf c = [=](float x, float z) {
            float b = shore(x, z);
            f3 g = cmix(p.g1, p.g2, noise(V(x * .5f, 2, z * .5f)) * 1.2f - .1f);
            if (s == SPRING && noise(V(x * .9f, 7, z * .9f)) > .68f) g = cmix(g, hex(0xF7C4D4), .6f);
            if (s == AUTUMN && noise(V(x * 1.3f, 7, z * 1.3f)) > .60f) g = cmix(g, pick0(p.leaf, x, z), .8f);
            if (s == WINTER) return cmix(g, hex(0xB9C4EA), .5f * noise(V(x * .25f, 1, z * .25f)));
            return cmix(cmix(p.earth, p.sand, noise(V(x, 1, z))), g,
                        sstep(-.05f, .30f, b + .35f * (noise(V(x * 1.7f, 4, z * 1.7f)) - .5f)));
        };
        E.place(E.add(terrain(h, c, cam, 130, n, .62f, 5 + season)), mI());
    }

    static f3 pick0(const Pal& p, float x, float z) { return p[int(h3(int(x * 6), 3, int(z * 6)) * p.size()) % p.size()]; }

    void grassField(Hf h, std::function<float(float, float)> dens, int n, float R, float H = .5f, float near_ = 0) {
        if (grassP.empty())
            for (int i = 0; i < 6; i++) grassP.push_back(E.add(grass(season == WINTER ? 24 : 85, H, .055f, pal.grass, pal.root, 50 + i)));
        for (int i = 0; i < n; i++) {
            float a = r.f() * 2 * PI, q = .6f * expf(r.f() * logf(R / .6f));
            if (r.f() < .3f) q = r.f() * R;
            if (q < near_) continue;
            float x = cam.x + cosf(a) * q, z = cam.y + sinf(a) * q;
            if (shore(x, z) < .04f || r.f() > dens(x, z)) continue;
            float ln = lane(x, z);
            if (ln < .5f && r.f() < .25f) continue;
            float s = r.r(.65f, 1.35f) * (1 + q * .025f) * mixf(.30f, 1, ln);
            E.place(pick1(grassP), mT(V(x, h(x, z), z)) * mRy(r.f() * 6.28f) * mS(V(s * (1 + q * .02f), s, s * (1 + q * .02f))), V(1),
                    false);
        }
    }

    int pick1(const std::vector<int>& v) { return v[r.u() % v.size()]; }

    void makeReeds() {
        for (int i = 0; i < 5; i++) reedP.push_back(E.add(reeds(26, 2.9f, pal.reed, pal.root, pal.cat, i % 2 ? 3 : 1, 120 + i)));
    }

    void reed(float x, float z, float s = 1) {
        if (reedP.empty()) makeReeds();
        E.place(pick1(reedP), mT(V(x, std::max(0.f, pondH(x, z)), z)) * mRy(r.f() * 6.28f) * mS(s), V(1), false);
    }

    void reedRing(int n, std::function<bool(float, float)> ok) {
        for (int i = 0; i < n * 30 && n > 0; i++) {
            float x = r.r(-24, 24), z = r.r(-18, 18);
            float b = shore(x, z);
            if (b < -1.1f || b > .3f || !ok(x, z)) continue;
            reed(x, z, r.r(.7f, 1.15f));
            n--;
        }
    }

    void makeTrees(int leaves = 150000) {
        for (int i = 0; i < 4; i++) {
            TreeOpt o;
            o.kind = season == WINTER             ? T_BARE
                     : i == 3                     ? T_POPLAR
                     : i == 2 && season != SPRING ? T_WILLOW
                     : season == SPRING           ? T_BLOSSOM
                                                  : T_ROUND;
            o.H = i == 3 ? 11 : 8.5f;
            o.leaf = i >= 2 ? pal.leaf2 : pal.leaf;
            o.leaves = 36000;
            o.seed = 240 + i;
            o.leafSz = .42f;
            o.snow = season == WINTER ? .75f : 0;
            if (season == WINTER) {
                o.bark = hex(0x6E6080);
                o.barkL = hex(0xA89AB4);
            }
            farP.push_back(E.add(tree(o)));
        }
        for (int i = 0; i < 3; i++) {
            TreeOpt o;
            o.kind = season == WINTER ? T_BARE : season == SPRING ? T_BLOSSOM : T_ROUND;
            o.H = 8.5f;
            o.leaf = pal.leaf;
            o.leaves = leaves;
            o.seed = 200 + i;
            o.snow = season == WINTER ? .75f : 0;
            o.leafSz = season == SPRING ? .20f : .235f;
            if (season == WINTER) {
                o.bark = hex(0x5E5068);
                o.barkL = hex(0x9A8AA4);
            }
            treeP.push_back(E.add(tree(o)));
        }
        for (int i = 0; i < 2; i++) {
            TreeOpt o;
            o.kind = season == WINTER ? T_BARE : i ? T_POPLAR : T_WILLOW;
            o.H = i ? 10 : 8;
            o.leaf = pal.leaf2;
            o.leaves = leaves;
            o.seed = 220 + i;
            o.snow = season == WINTER ? .75f : 0;
            tree2P.push_back(E.add(tree(o)));
        }
    }

    void treeAt(Hf h, float x, float z, float s = 1, int k = -1) {
        int p = k >= 10                            ? tree2P[k - 10]
                : k >= 0                           ? treeP[k]
                : simd_length(f2{x, z} - cam) > 24 ? pick1(farP)
                                                   : pick1(r.f() < .7f ? treeP : tree2P);
        float v = r.r(.88f, 1.08f);
        E.place(p, mT(V(x, h(x, z) - .1f, z)) * mRy(r.f() * 6.28f) * mS(V(s, s * r.r(.9f, 1.12f), s)), V(v, v, v));
    }

    void treeLine(Hf h, int n, float b0, float b1, std::function<bool(float, float)> ok) {
        for (int i = 0; i < n * 40 && n > 0; i++) {
            float x = r.r(-60, 60), z = r.r(-52, 52);
            float b = shore(x, z);
            if (b < b0 || b > b1 || !ok(x, z)) continue;
            treeAt(h, x, z, r.r(.75f, 1.2f));
            n--;
        }
    }

    void makeLily() {
        for (int i = 0; i < 4; i++) lilyP.push_back(E.add(lily(1, pal.lilyc, 300 + i)));
        lotusP = E.add(lotus(.30f, hex(0xFFF3E4), hex(0xF29AB8), 310));
    }

    void lilies(int n, std::function<bool(float, float)> ok, float s0 = .28f, float s1 = .72f, float fl = .14f) {
        if (lilyP.empty()) makeLily();
        std::vector<f3> put;
        for (int i = 0; i < n * 40 && n > 0; i++) {
            float x = r.r(-20, 20), z = r.r(-15, 15);
            float b = shore(x, z);
            float cl = noise(V(x * .28f, 9, z * .28f));
            if (b > -1.0f || cl < .52f || !ok(x, z)) continue;
            float s = r.r(s0, s1);
            bool hit = false;
            for (auto& p : put)
                if (simd_length(f2{p.x - x, p.y - z}) < (p.z + s) * .92f) hit = true;
            if (hit) continue;
            put.push_back(V(x, z, s));
            E.place(pick1(lilyP), mT(V(x, 0, z)) * mRy(r.f() * 6.28f) * mS(V(s, 1, s)));
            if (r.f() < fl) E.place(lotusP, mT(V(x + s * .3f, .02f, z)) * mRy(r.f() * 6) * mS(r.r(.8f, 1.2f)), V(1), false);
            n--;
        }
    }

    void makeFlowers() {
        if (season == SUMMER) {
            flowP = {E.add(flowers(9, .55f, {hex(0xFFFFFF), hex(0xFFF4DC)}, hex(0xFFC22E), hex(0x5E9440), 401)),
                     E.add(flowers(8, .85f, {hex(0x8A62C8), hex(0xB48AE0)}, hex(0xFFE070), hex(0x5E9440), 402, .6f, 0, .10f, 1)),
                     E.add(flowers(9, .5f, {hex(0xF2708A), hex(0xFFA0A8)}, hex(0xFFE070), hex(0x5E9440), 403)),
                     E.add(flowers(9, .45f, {hex(0xFFC22E), hex(0xFFDC60)}, hex(0xE08A1E), hex(0x5E9440), 404))};
        } else {
            flowP = {E.add(flowers(9, .5f, {hex(0xFFFFFF), hex(0xFFE4EC)}, hex(0xFFC22E), hex(0x7DB850), 411)),
                     E.add(flowers(8, .6f, {hex(0xF7A1C0), hex(0xFF7FA6)}, hex(0xFFE070), hex(0x7DB850), 412, .6f, 6, .13f, 2)),
                     E.add(flowers(9, .7f, {hex(0x9A8AE8), hex(0xC0B0F4)}, hex(0xFFE070), hex(0x7DB850), 413, .6f, 0, .10f, 1)),
                     E.add(flowers(9, .5f, {hex(0xFFD23F), hex(0xFFE98A)}, hex(0xE08A1E), hex(0x7DB850), 414, .6f, 6, .12f, 2))};
        }
    }

    void flowerField(Hf h, int n, float R, std::function<float(float, float)> dens) {
        if (flowP.empty()) makeFlowers();
        for (int i = 0; i < n; i++) {
            float a = r.f() * 2 * PI, q = .8f + r.f() * R;
            float x = cam.x + cosf(a) * q, z = cam.y + sinf(a) * q;
            if (shore(x, z) < .35f || lane(x, z) < .9f || r.f() > dens(x, z) * sstep(.40f, .62f, noise(V(x * .5f, 21, z * .5f)) + .1f))
                continue;
            int k = int(noise(V(x * .22f, 31, z * .22f)) * 1.6f * flowP.size()) % flowP.size();
            E.place(flowP[k], mT(V(x, h(x, z), z)) * mRy(r.f() * 6.28f) * mS(r.r(.8f, 1.25f)), V(1), false);
        }
    }

    void ridges(float hgt = 9) { E.place(E.add(ridge(105, hgt, pal.ridge, 9000, 21 + season, 0, 2 * PI, 3.4f)), mI(), V(1), false); }

    void water(f3 right, int n = 60000, float sz = .30f) { E.place(E.add(waterStrokes(cam, right, n, 90, sz, 31)), mI(), V(1), false); }
};
