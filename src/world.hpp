// 环境建模：地形、草、芦苇、树、荷叶、花、天空、水面、农家院。
#pragma once
#include "models.hpp"
typedef std::function<float(float, float)> Hf;
typedef std::function<f3(float, float)> Cf;
typedef std::vector<f3> Pal;

static f3 pick(const Pal& p, Rng& r) {
    return p[r.u() % p.size()];
}

// 地形：网格 + 以焦点为中心由密到疏的笔触
static Part terrain(Hf h, Cf col, f2 foc, float R, int n, float sz, uint64_t seed, float ang = .5f,
                    std::vector<int> br = {B_CHUNK, B_FLAT, B_STREAK}) {
    Part P;
    int N = 280;
    auto wr = [=](float t) {
        float s = t * 2 - 1;
        return R * (s < 0 ? -1.f : 1.f) * powf(fabsf(s), 1.9f);
    };
    P.m.v.resize(size_t(N + 1) * (N + 1));
    MeshV* vp = P.m.v.data();
    dispatch_apply(N + 1, DISPATCH_APPLY_AUTO, ^(size_t j) {
      for (int i = 0; i <= N; i++) {
          float x = foc.x + wr(i / float(N)), z = foc.y + wr(j / float(N)), e = .08f;
          MeshV v;
          v.p = V(x, h(x, z), z);
          v.n = norm(V(h(x - e, z) - h(x + e, z), 2 * e, h(x, z - e) - h(x, z + e)));
          v.c = col(x, z) * .55f;
          vp[j * (N + 1) + i] = v;
      }
    });
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            uint32_t a = j * (N + 1) + i, b = a + N + 1;
            for (uint32_t k : {a, b, a + 1, a + 1, b, b + 1}) P.m.i.push_back(k);
        }
    P.s.resize(n);
    GStroke* o = P.s.data();
    dispatch_apply(n / 1024 + 1, DISPATCH_APPLY_AUTO, ^(size_t bi) {
      Rng r(seed * 101 + bi);
      for (int k = int(bi) * 1024; k < std::min(n, int(bi + 1) * 1024); k++) {
          float a = r.f() * 2 * PI, q = .5f * expf(r.f() * logf(R / .5f));
          if (r.f() < .15f) q = r.f() * 4;
          float x = foc.x + cosf(a) * q, z = foc.y + sinf(a) * q, e = .1f, y = h(x, z);
          o[k].len = 0;
          if (y < -.25f) continue;
          f3 nn = norm(V(h(x - e, z) - h(x + e, z), 2 * e, h(x, z - e) - h(x, z + e)));
          float s = sz * (.35f + .11f * q) * r.r(.7f, 1.3f);
          float th = r.g() * ang + (noise(V(x * .4f, 3, z * .4f)) - .5f) * 1.2f;
          f3 t = V(cosf(th), 0, sinf(th));
          t -= nn * simd_dot(t, nn);
          o[k] =
              mk(V(x, y + .01f, z), nn, t, jitter(col(x, z), r, .08f, .20f), s * 1.6f, s * .62f, br[r.u() % br.size()], F_TWOSIDED, r.f());
          o[k].bias = r.f() * .02f;
      }
    });
    P.s.erase(std::remove_if(P.s.begin(), P.s.end(), [](const GStroke& s) { return s.len <= 0; }), P.s.end());
    return P;
}

static Part grass(int n, float hgt, float wid, Pal cols, f3 root, uint64_t seed, float R = .5f, float lean = .35f) {
    Part P;
    P.proxy = P.under = false;
    Rng r(seed);
    for (int i = 0; i < n; i++) {
        float a = r.f() * 2 * PI, q = sqrtf(r.f()) * R;
        f3 p = V(cosf(a) * q, -.03f, sinf(a) * q);
        float H = hgt * r.r(.55f, 1.2f);
        f3 d = norm(V(r.g() * lean, 1, r.g() * lean));
        f3 c = pick(cols, r);
        f3 nn = norm(V(r.g(), .8f, r.g()));
        GStroke s = mk(p + d * H * .5f, nn, d, jitter(cmix(c, root, .15f), r, .10f, .16f), H, wid * r.r(.7f, 1.3f), B_BLADE,
                       F_TWOSIDED | F_LEAF, r.f());
        s.wind = H * .55f;
        s.bend = r.g() * .16f;
        P.s.push_back(s);
        if (r.f() < .5f) {
            GStroke k = s;
            k.len = H * .5f;
            k.p = p + d * H * .24f;
            k.c = jitter(root, r, .1f, .1f);
            k.wid *= 1.1f;
            k.wind = H * .1f;
            P.s.push_back(k);
        }
    }
    return P;
}

// 芦苇与香蒲
static Part reeds(int n, float H, Pal cols, f3 root, f3 cat, int nCat, uint64_t seed, float R = .7f) {
    Part P;
    P.under = false;
    P.proxy = false;
    Rng r(seed);
    for (int i = 0; i < n + nCat; i++) {
        bool ct = i >= n;
        float a = r.f() * 2 * PI, q = sqrtf(r.f()) * R;
        f3 p = V(cosf(a) * q, -.4f, sinf(a) * q);
        float h = H * r.r(.6f, 1.15f) * (ct ? 1.05f : 1);
        f3 lean = V(r.g() * (ct ? .12f : .30f), 0, r.g() * (ct ? .12f : .30f));
        f3 c = jitter(pick(cols, r), r, .08f, .12f);
        f3 nn = norm(V(r.g(), .3f, r.g() + .4f));
        int sg = 4;
        f3 a0 = p;
        for (int k = 0; k < sg; k++) {
            float u1 = (k + 1.f) / sg;
            f3 b = p + V(0, h * u1 * (1 - (ct ? 0 : .10f) * u1), 0) + lean * h * u1 * u1;
            f3 d = b - a0;
            bool last = k == sg - 1;
            float w = (ct ? .045f : .085f * r.r(.8f, 1.3f)) * (1 - .35f * u1);
            GStroke s = mk((a0 + b) * .5f, nn, d, cmix(root, c, .25f + .75f * u1), simd_length(d) * (last ? 1.15f : 1.25f),
                           w * (last && !ct ? 1.3f : 1), last && !ct ? B_BLADE : B_STREAK, F_TWOSIDED | F_LEAF, r.f());
            s.wind = .22f * h * (u1 * u1 - (k / float(sg)) * (k / float(sg))) + .0f;
            s.wind = .10f * h * u1 * u1;
            P.s.push_back(s);
            if (ct && last) {
                f3 dd = norm(d);
                f3 cp = b + dd * h * .06f;
                for (int m = 0; m < 26; m++) {
                    float th = r.f() * 2 * PI;
                    f3 o = V(cosf(th), 0, sinf(th));
                    GStroke g =
                        mk(cp + o * .055f + dd * r.r(-.17f, .17f), o, dd, jitter(cat, r, .12f, .1f), .16f, .045f, B_CHUNK, F_LEAF, r.f());
                    g.wind = .115f * h;
                    g.bias = .02f;
                    P.s.push_back(g);
                }
                GStroke t = mk(cp + dd * .30f, nn, dd, cat, .26f, .022f, B_BLADE, F_TWOSIDED | F_LEAF, r.f());
                t.wind = .12f * h;
                P.s.push_back(t);
            }
            a0 = b;
        }
    }
    return P;
}

// 树：递归枝干 + 叶簇
enum { T_ROUND, T_WILLOW, T_BLOSSOM, T_BARE, T_POPLAR };

struct TreeOpt {
    int kind = T_ROUND;
    float H = 6;
    Pal leaf;
    f3 bark = hex(0x5A4035), barkL = hex(0xA88468);
    int leaves = 9000;
    float leafSz = .30f;
    uint64_t seed = 1;
    float snow = 0;
    float dens = 1;
};

static Part tree(TreeOpt o) {
    Part P;
    Rng r(o.seed);
    std::vector<f3> tips;
    std::vector<float> tr;
    f3 bk = o.bark;
    float H = o.H;
    std::function<void(f3, f3, float, float, int)> br = [&](f3 a, f3 d, float L, float rad, int dep) {
        f3 b = a + d * L;
        int seg = dep == 0 ? 5 : 3;
        f3 pa = a, dd = d;
        for (int s = 0; s < seg; s++) {
            f3 nd = norm(dd + V(r.g(), r.g() * .4f + (o.kind == T_WILLOW ? -.02f : .10f), r.g()) * .16f);
            f3 pb = pa + nd * (L / seg);
            float r0 = rad * (1 - .55f * s / seg), r1 = rad * (1 - .55f * (s + 1) / seg);
            int sides = 7;
            uint32_t bs = P.m.v.size();
            f3 x = norm(simd_cross(nd, V(.31f, .1f, .9f))), y = simd_cross(nd, x);
            for (int e = 0; e < 2; e++)
                for (int k = 0; k < sides; k++) {
                    float an = k * 2 * PI / sides;
                    f3 on = x * cosf(an) + y * sinf(an);
                    MeshV v;
                    v.p = (e ? pb : pa) + on * (e ? r1 : r0) * .92f;
                    v.n = on;
                    v.c = bk * .5f;
                    P.m.v.push_back(v);
                }
            for (int k = 0; k < sides; k++) {
                uint32_t i0 = bs + k, i1 = bs + (k + 1) % sides;
                for (uint32_t q : {i0, i1, i0 + sides, i1, i1 + sides, i0 + sides}) P.m.i.push_back(q);
            }
            int ns = std::max(5, int(26 * L / seg * (.4f + rad * 3) / (.3f + rad)));
            for (int k = 0; k < ns; k++) {
                float an = r.f() * 2 * PI, u = r.f();
                f3 on = x * cosf(an) + y * sinf(an);
                float rr = mixf(r0, r1, u);
                f3 c = cmix(bk, o.barkL, r.f() * .7f * sat(on.y * .3f + .6f));
                bool sn = o.snow > 0 && on.y > .25f && r.f() < o.snow;
                GStroke s = mk(mixv(pa, pb, u) + on * rr, on, nd + on * .05f, jitter(sn ? hex(0xEEF2FA) : c, r, .10f, .12f),
                               std::max(.18f, L / seg * .6f), std::max(.030f, rr * .75f), sn ? B_CHUNK : B_STREAK, 0, r.f());
                s.bias = sn ? .06f : 0;
                P.s.push_back(s);
            }
            pa = pb;
            dd = nd;
        }
        b = pa;
        if (dep >= (o.kind == T_BARE ? 5 : 4) || rad < .02f) {
            tips.push_back(b);
            return;
        }
        int nb = dep == 0 ? 4 : (r.f() < .55f ? 3 : 2);
        for (int k = 0; k < nb; k++) {
            float an = (k + r.f() * .7f) * 2 * PI / nb;
            f3 x = norm(simd_cross(dd, V(.3f, .2f, .9f))), y = simd_cross(dd, x);
            float sp = o.kind == T_POPLAR ? .28f : r.r(.45f, .95f);
            f3 nd = norm(dd + (x * cosf(an) + y * sinf(an)) * sp + V(0, o.kind == T_BARE ? .12f : .16f, 0));
            br(b, nd, L * r.r(.62f, .82f), rad * .60f, dep + 1);
        }
        if (dep >= 2) tips.push_back(b);
    };
    br(V(0, -.2f, 0), norm(V(r.g() * .12f, 1, r.g() * .12f)), H * .34f, H * .042f, 0);
    if (o.kind == T_BARE) return P;
    f3 cen = V(0);
    for (auto& t : tips) cen += t;
    cen = cen / float(tips.size());
    float CR = H * (o.kind == T_POPLAR ? .10f : .155f);
    float ylo = 1e9f, yhi = -1e9f;
    for (auto& t : tips) {
        ylo = std::min(ylo, t.y);
        yhi = std::max(yhi, t.y);
    }
    if (o.kind == T_WILLOW) {
        int ns = o.leaves / 24;
        for (int i = 0; i < ns; i++) {
            f3 t = tips[r.u() % tips.size()] + V(r.g(), r.g() * .5f, r.g()) * CR * .9f;
            f3 out = norm(V(t.x - cen.x, .1f, t.z - cen.z));
            float L = H * r.r(.25f, .66f);
            L = std::min(L, t.y - .25f);
            if (L < .3f) continue;
            f3 c = pick(o.leaf, r);
            int sg = 7;
            f3 p = t;
            for (int k = 0; k < sg; k++) {
                float u = (k + 1.f) / sg;
                f3 q = t + out * (sinf(u * 1.4f) * .55f) + V(0, -L * u, 0);
                f3 d = q - p;
                for (int m = 0; m < 3; m++) {
                    GStroke s =
                        mk((p + q) * .5f + V(r.g(), r.g() * .3f, r.g()) * .10f, norm(out + V(0, .35f, 0)), d + V(r.g(), 0, r.g()) * .06f,
                           jitter(cmix(c, o.leaf[0], .4f * (1 - u)), r, .10f, .14f), simd_length(d) * r.r(1.1f, 1.6f),
                           o.leafSz * r.r(.16f, .30f), m ? B_LEAF : B_BLADE, F_TWOSIDED | F_LEAF, r.f());
                    s.wind = .10f + .75f * u * u;
                    P.s.push_back(s);
                }
                p = q;
            }
        }
        append(P.m, sphereMesh(cen + V(0, H * .04f, 0), V(H * .20f, H * .13f, H * .20f), 12, 8, o.leaf[0] * .4f));
        return P;
    }
    int per = std::max(12, int(o.leaves / tips.size()));
    bool bl = o.kind == T_BLOSSOM;
    f3 sky = hex(0x9FB4E0);
    for (auto& t : tips) {
        float cr = CR * r.r(.8f, 1.35f);
        if (!bl || r.f() < .5f) append(P.m, sphereMesh(t, V(cr * (bl ? .35f : .52f)), 9, 6, o.leaf[0] * .5f));
        f3 cc = pick(o.leaf, r);
        float lo = (t.y - ylo) / std::max(.1f, yhi - ylo);
        for (int k = 0; k < per; k++) {
            float lay = k / float(per);
            int L = lay < .22f ? 0 : lay < .66f ? 1 : 2;
            f3 d = norm(V(r.g(), r.g() * .9f + (L == 2 ? .35f : .05f), r.g()));
            float q = L == 0 ? .75f * powf(r.f(), .4f) : L == 1 ? .95f * powf(r.f(), .28f) : r.r(.85f, 1.22f);
            f3 p = t + d * cr * q * V(1, .86f, 1);
            f3 n = norm(norm(p - cen) * .8f + d * .9f + V(0, .25f, 0));
            f3 tg = simd_cross(n, V(r.g(), r.g() * .3f, r.g())) + V(0, -.35f, 0);
            f3 c;
            if (L == 0)
                c = cmix(o.leaf[0], bl ? cc : sky, bl ? .35f : .12f * r.f());
            else if (L == 1)
                c = cmix(cmix(cc, pick(o.leaf, r), .55f), o.leaf[0], .35f * (1 - lo) + .25f * sat(-d.y));
            else
                c = cmix(o.leaf[2 % o.leaf.size()], o.leaf[3 % o.leaf.size()], r.f());
            float sz = o.leafSz * (L == 0 ? 2.0f : L == 1 ? 1.15f : .72f) * r.r(.65f, 1.35f);
            int b = bl       ? (L == 2        ? B_PETAL
                                : r.f() < .6f ? B_DAB
                                              : B_CHUNK)
                    : L == 0 ? B_CHUNK
                             : (r.f() < .45f  ? B_CHUNK
                                : r.f() < .5f ? B_LEAF
                                : r.f() < .5f ? B_FLAT
                                              : B_DAB);
            GStroke s = mk(p, n, tg, jitter(c, r, .07f, .16f), sz, sz * r.r(.36f, .62f), b, F_TWOSIDED | F_LEAF, r.f());
            s.wind = L == 2 ? .13f : .07f;
            s.bias = .06f * L;
            P.s.push_back(s);
        }
    }
    return P;
}

static Part lily(float R, Pal cols, uint64_t seed) {
    Part P;
    Rng r(seed);
    float nt = r.f() * 6.28f;
    int N = 28;
    MeshV c;
    c.p = V(0, .012f, 0);
    c.n = V(0, 1, 0);
    c.c = cols[0] * .5f;
    P.m.v.push_back(c);
    for (int i = 0; i <= N; i++) {
        float a = nt + .22f + (2 * PI - .44f) * i / N;
        float q = R * (.94f + .05f * sinf(a * 5));
        MeshV v = c;
        v.p = V(cosf(a) * q, .012f + .02f * sinf(a * 3), sinf(a) * q);
        P.m.v.push_back(v);
    }
    for (uint32_t i = 1; i <= (uint32_t)N; i++)
        for (uint32_t k : {0u, i + 1, i}) P.m.i.push_back(k);
    for (int i = 0; i < 420; i++) {
        float a = nt + .20f + (2 * PI - .40f) * r.f(), q = sqrtf(r.f()) * R * .93f;
        f3 d = V(cosf(a), 0, sinf(a));
        bool vein = i % 16 == 0;
        f3 col = vein ? cmix(cols.back(), V(1, 1, .8f), .15f)
                      : cmix(cmix(cols[0], cols[1], noise(d * 2.2f + V(seed)) * 1.3f), pick(cols, r), .28f);
        if (!vein && r.f() < .10f) col = cmix(col, hex(0x8FB0E0), .45f);
        GStroke s = mk(d * (vein ? R * .5f : q) + V(0, .02f, 0), norm(V(r.g() * .1f, 1, r.g() * .1f)),
                       d + V(-d.z, 0, d.x) * (vein ? 0 : r.g() * .3f), jitter(col, r, .07f, .12f), vein ? R * .85f : R * r.r(.34f, .55f),
                       vein ? R * .016f : R * r.r(.05f, .10f), vein ? B_LINE : (r.f() < .5f ? B_FLAT : B_STREAK), F_TWOSIDED, r.f());
        s.bias = vein ? .03f : 0;
        P.s.push_back(s);
    }
    return P;
}

static Part lotus(float R, f3 inner, f3 outer, uint64_t seed) {
    Part P;
    P.proxy = P.under = false;
    Rng r(seed);
    for (int ring = 0; ring < 4; ring++) {
        int n = 9 - ring;
        for (int i = 0; i < n; i++) {
            float a = (i + ring * .5f + r.f() * .2f) * 2 * PI / n, el = .22f + ring * .34f;
            f3 d = V(cosf(a) * cosf(el), sinf(el), sinf(a) * cosf(el));
            f3 nn = norm(V(-cosf(a) * sinf(el), cosf(el), -sinf(a) * sinf(el)));
            for (int k = 0; k < 3; k++) {
                GStroke s = mk(d * R * (.52f - .05f * ring) + V(0, .04f, 0), nn, d + V(r.g(), 0, r.g()) * .05f,
                               jitter(cmix(outer, inner, .25f * ring + .1f * k), r, .05f, .1f), R * (1 - .10f * ring) * (1 - .12f * k),
                               R * .44f * (1 - .22f * k), B_PETAL, F_TWOSIDED | F_LEAF, r.f());
                s.bend = -.14f;
                s.bias = .004f * k;
                P.s.push_back(s);
            }
        }
    }
    for (int i = 0; i < 26; i++) {
        f3 d = norm(V(r.g() * .6f, 1, r.g() * .6f));
        GStroke s =
            mk(d * R * .28f + V(0, .05f, 0), d, d, jitter(hex(0xFFC933), r, .1f, .1f), R * .22f, R * .05f, B_CHUNK, F_TWOSIDED, r.f());
        s.bias = .05f;
        P.s.push_back(s);
    }
    return P;
}

// 小野花：花茎、叶、花头
static Part flowers(int n, float H, Pal pet, f3 core, f3 stem, uint64_t seed, float R = .6f, int petals = 7, float fs = .10f,
                    int style = 0) {
    Part P;
    P.proxy = P.under = false;
    Rng r(seed);
    for (int i = 0; i < n; i++) {
        float a = r.f() * 2 * PI, q = sqrtf(r.f()) * R, h = H * r.r(.6f, 1.2f);
        f3 b = V(cosf(a) * q, 0, sinf(a) * q), ln = V(r.g() * .18f, 0, r.g() * .18f) * h, t = b + V(0, h, 0) + ln;
        GStroke s = mk((b + t) * .5f, V(.3f, .3f, 1), t - b, jitter(stem, r, .1f, .1f), h, .028f, B_STREAK, F_TWOSIDED | F_LEAF, r.f());
        s.wind = h * .35f;
        P.s.push_back(s);
        f3 c = pick(pet, r);
        float wd = h * .32f;
        if (style == 1) {
            for (int k = 0; k < 26; k++) {
                float u = k / 26.f, an = k * 2.4f;
                f3 o = V(cosf(an), .3f, sinf(an));
                GStroke g = mk(t + V(0, (u - .55f) * h * .5f, 0) + o * .045f * (1.15f - u), norm(o), o + V(0, .8f, 0),
                               jitter(c, r, .10f, .12f), fs * .8f, fs * .5f, B_DAB, F_TWOSIDED | F_LEAF, r.f());
                g.wind = wd;
                P.s.push_back(g);
            }
            continue;
        }
        f3 up = norm(V(r.g() * .5f, 1, r.g() * .5f + .35f)), x = norm(simd_cross(up, V(0, .1f, 1))), y = simd_cross(up, x);
        for (int k = 0; k < petals; k++) {
            float an = k * 2 * PI / petals;
            f3 d = norm(x * cosf(an) + y * sinf(an) + up * (style == 2 ? 1.3f : .25f));
            GStroke g = mk(t + d * fs * .55f, up, d, jitter(c, r, .06f, .10f), fs * 1.1f, fs * .62f, B_PETAL, F_TWOSIDED | F_LEAF, r.f());
            g.wind = wd;
            P.s.push_back(g);
        }
        if (style == 0)
            for (int k = 0; k < 4; k++) {
                GStroke g = mk(t + up * .015f + V(r.g(), 0, r.g()) * .012f, up, x, jitter(core, r, .1f, .1f), fs * .45f, fs * .38f, B_DAB,
                               F_TWOSIDED, r.f());
                g.wind = wd;
                g.bias = .03f;
                P.s.push_back(g);
            }
    }
    return P;
}

// 远山与树线剪影
static Part ridge(float R, float hgt, Pal cols, int n, uint64_t seed, float a0 = 0, float a1 = 2 * PI, float sz = 2.2f) {
    Part P;
    P.proxy = false;
    P.under = false;
    Rng r(seed);
    for (int i = 0; i < n; i++) {
        float a = r.r(a0, a1), hh = hgt * (.35f + .9f * fbm(V(a * 7 + seed, 1, 2)) + .35f * fbm(V(a * 31, 4, seed)));
        float y = hh * powf(r.f(), .7f);
        f3 d = V(sinf(a), 0, cosf(a));
        f3 c = cmix(cols[0], pick(cols, r), .35f + .65f * y / hgt);
        GStroke s = mk(d * (R + r.g() * 3 - y * .2f) + V(0, y, 0), norm(V(-d.x, .5f, -d.z)),
                       V(-d.z, r.g() * .8f + .4f, d.x) + V(0, r.g(), 0), jitter(c, r, .07f, .14f), sz * r.r(.7f, 1.5f), sz * r.r(.4f, .7f),
                       r.f() < .5f ? B_DAB : B_CHUNK, F_TWOSIDED | F_LEAF, r.f());
        P.s.push_back(s);
    }
    return P;
}

// 天空：大笔触穹顶
struct SkyOpt {
    f3 top, mid, hor;
    f3 glow = V(0);
    f3 glowDir = V(0, .1f, -1);
    float glowP = 8;
    f3 cloudL = V(1), cloudD = V(.7f, .7f, .8f);
    float cover = .45f;
    float cf = 1;
    uint64_t seed = 1;
    int n = 16000;
    float stars = 0;
};

static Part skyDome(const SkyOpt& o) {
    Part P;
    P.proxy = P.under = false;
    Rng r(o.seed);
    float R = 420;
    auto base = [&](f3 d) {
        float y = sat(d.y);
        f3 c = cmix(o.hor, o.mid, sstep(0, .30f, y));
        c = cmix(c, o.top, sstep(.22f, .85f, y));
        float g = powf(sat(simd_dot(d, norm(o.glowDir))), o.glowP);
        return c + o.glow * g;
    };
    auto cl = [&](f3 d) {
        f3 q = V(d.x, d.y * 2.4f, d.z) / (d.y + .35f) * 1.6f * o.cf;
        return fbm(q + V(o.seed * 3.7f), 5);
    };
    for (int i = 0; i < o.n; i++) {
        float y = powf(r.f(), 1.5f) * 1.02f - .03f, a = r.f() * 2 * PI, q = sqrtf(std::max(0.f, 1 - y * y));
        f3 d = V(sinf(a) * q, y, cosf(a) * q);
        f3 c = base(d);
        float k = cl(d), ck = sstep(1 - o.cover - .06f, 1 - o.cover + .10f, k + .22f);
        bool cloud = r.f() < ck;
        f3 tg = V(cosf(a), 0, -sinf(a));
        float th = (noise(d * 5 + V(o.seed)) - .5f) * 2.2f + r.g() * .2f;
        f3 up = simd_cross(tg, d) * -1.f;
        tg = tg * cosf(th) + up * sinf(th);
        if (cloud) {
            float lit = sstep(-.05f, .09f, cl(d) - cl(norm(d + norm(o.glowDir) * .10f + V(0, .05f, 0)))) * .6f + .4f * sat(k * 1.6f - .5f);
            c = cmix(cmix(c, cmix(o.cloudD, o.cloudL, lit), .88f), base(d), .12f);
        }
        float s = (cloud ? 26 : 38) * r.r(.6f, 1.3f) * (.55f + .6f * y);
        GStroke g = mk(d * (R - (cloud ? 14 : 0) - r.f() * 6), d * -1.f, tg, jitter(c, r, .022f, .10f), s * 1.7f, s * .55f,
                       cloud ? (r.f() < .5f ? B_CHUNK : B_STREAK) : (r.f() < .6f ? B_FLAT : B_STREAK), F_NOLIGHT | F_TWOSIDED, r.f());
        P.s.push_back(g);
    }
    for (int i = 0; i < int(o.stars * 900); i++) {
        float y = r.f() * .95f + .04f, a = r.f() * 2 * PI, q = sqrtf(1 - y * y);
        f3 d = V(sinf(a) * q, y, cosf(a) * q);
        float b = powf(r.f(), 3);
        GStroke g = mk(d * (R - 40), d * -1.f, V(cosf(a), 0, -sinf(a)), V(1, .95f, .8f) * (.5f + 1.4f * b), 2.4f + 6 * b, 2.4f + 6 * b,
                       B_SPARK, F_GLOW | F_NOLIGHT | F_TWOSIDED, r.f());
        P.s.push_back(g);
    }
    return P;
}

// 太阳或月亮：叠涂的圆盘与光晕
static Part disc(f3 dir, float R, float rad, f3 core, f3 edge, f3 halo, float hs, uint64_t seed) {
    Part P;
    P.proxy = P.under = false;
    Rng r(seed);
    f3 d = norm(dir), x = norm(simd_cross(V(0, 1, 0), d)), y = simd_cross(d, x);
    GStroke h = mk(d * (R + 2), d * -1.f, x, halo, rad * hs * 2, rad * hs * 2, B_GLOW, F_GLOW | F_NOLIGHT | F_TWOSIDED, .3f);
    P.s.push_back(h);
    for (int i = 0; i < 260; i++) {
        float q = sqrtf(r.f()) * rad * .86f, a = r.f() * 2 * PI;
        f3 o = x * cosf(a) + y * sinf(a), t = y * cosf(a) - x * sinf(a);
        f3 c = cmix(core, edge, powf(q / rad, 2) + .25f * noise(o * q / rad * 3.f + V(seed)));
        GStroke s = mk(d * (R - r.f()) + o * q, d * -1.f, t, jitter(c, r, .02f, .04f), rad * .42f, rad * .16f,
                       r.f() < .5f ? B_CHUNK : B_FLAT, F_NOLIGHT | F_TWOSIDED, r.f());
        P.s.push_back(s);
    }
    return P;
}

// 水面：横向短笔触，近密远疏
static Part waterStrokes(f2 foc, f3 right, int n, float R, float sz, uint64_t seed) {
    Part P;
    P.proxy = P.under = false;
    Rng r(seed);
    right = norm(V(right.x, 0, right.z));
    f3 fw = V(-right.z, 0, right.x);
    for (int i = 0; i < n; i++) {
        float a = r.f() * 2 * PI, q = .4f * expf(r.f() * logf(R / .4f));
        if (r.f() < .2f) q = r.f() * 7;
        f3 p = V(foc.x + cosf(a) * q, .006f, foc.y + sinf(a) * q);
        float s = sz * (.30f + .085f * q) * r.r(.6f, 1.5f);
        GStroke g = mk(p, V(0, 1, 0), right + fw * r.g() * .08f, V(1) * r.r(.94f, 1.06f), s * 2.3f, s * r.r(.40f, .72f),
                       r.f() < .45f ? B_FLAT : (r.f() < .4f ? B_STREAK : B_CHUNK), F_WATER | F_TWOSIDED, r.f());
        P.s.push_back(g);
    }
    return P;
}

// 通用盒体笔触（木板、篱笆、屋子）
static Part boxPart(f3 b, f3 col, f3 dark, f3 light, int n, float len, float wid, f3 grain, uint64_t seed, float round = .02f) {
    Part P;
    Sdf f = [=](f3 p) {
        return sdBox(p, b, round);
    };
    float cell = std::max(.02f, std::min(b.x, std::min(b.y, b.z)) * .5f);
    cell = std::max(cell, simd_reduce_max(b) * 2 / 60);
    solid(
        P, f, -b - V(cell * 2), b + V(cell * 2), cell, [=](f3 p, f3) { return cmix(col, light, .45f * noise(p * V(5, 3, 5))); }, dark, n,
        len, wid, [=](f3, f3) { return grain; }, {B_STREAK, B_FLAT, B_DRY}, 0, seed, .08f, .1f, .01f, .08f);
    return P;
}

// 巢与蛋
static Part nest(float R, uint64_t seed) {
    Part P;
    Rng r(seed);
    Pal c = {hex(0xD9A94E), hex(0xB07A34), hex(0xF0D080), hex(0x8A5A2C), hex(0xE3BE6A)};
    int nu = 36, nv = 12;
    for (int i = 0; i <= nu; i++)
        for (int j = 0; j <= nv; j++) {
            float a = i * 2 * PI / nu, b = j * 2 * PI / nv;
            f3 cd = V(cosf(a), 0, sinf(a));
            f3 n = cd * cosf(b) + V(0, sinf(b), 0);
            MeshV v;
            v.p = cd * R + n * R * .28f * V(1, .8f, 1) + V(0, R * .16f, 0);
            v.n = n;
            v.c = hex(0x5A3A20);
            P.m.v.push_back(v);
        }
    for (int i = 0; i < nu; i++)
        for (int j = 0; j < nv; j++) {
            uint32_t a = i * (nv + 1) + j, b = a + nv + 1;
            for (uint32_t k : {a, a + 1, b, b, a + 1, b + 1}) P.m.i.push_back(k);
        }
    for (int i = 0; i < 2600; i++) {
        float a = r.f() * 2 * PI, b = r.f() * 2 * PI;
        f3 cd = V(cosf(a), 0, sinf(a));
        f3 n = cd * cosf(b) + V(0, sinf(b), 0);
        f3 t = V(-sinf(a), r.g() * .5f, cosf(a)) + cd * r.g() * .45f;
        if (t.y > .5f) t.y = .5f;
        GStroke s = mk(cd * R + n * R * r.r(.27f, .33f) * V(1, .8f, 1) + V(0, R * .16f, 0), n, t, jitter(pick(c, r), r, .12f, .1f),
                       R * r.r(.30f, .62f), R * .030f, r.f() < .7f ? B_STREAK : B_BLADE, F_TWOSIDED, r.f());
        s.bias = r.f() * .06f;
        s.bend = r.g() * .1f;
        P.s.push_back(s);
    }
    for (int i = 0; i < 500; i++) {
        float a = r.f() * 2 * PI, q = sqrtf(r.f()) * R * .8f;
        GStroke s = mk(V(cosf(a) * q, R * .08f, sinf(a) * q), V(0, 1, 0), V(r.g(), .1f, r.g()), jitter(pick(c, r), r, .1f, .1f), R * .45f,
                       R * .035f, B_STREAK, F_TWOSIDED, r.f());
        P.s.push_back(s);
    }
    return P;
}

// 蛋：上半壳与下半壳沿锯齿线分开；half=0 整颗，1 上，2 下
static float eggZig(f3 p) {
    return .10f + .075f * (fabsf(fmodf(atan2f(p.z, p.x) * 11 / (2 * PI) + 40, 1.f) - .5f) * 4 - 1);
}

static Part egg(f3 col, f3 spot, int half, uint64_t seed) {
    Part P;
    Sdf f = [=](f3 p) {
        float d =
            sdEll(V(p.x, p.y - .03f, p.z), V(mixf(.40f, .335f, sat(p.y * 1.2f + .4f)), .50f, mixf(.40f, .335f, sat(p.y * 1.2f + .4f))));
        if (half) {
            d = std::max(d, -(d + .035f));
            float z = p.y - eggZig(p);
            d = std::max(d, half == 1 ? -z : z);
        }
        return d;
    };
    Fn3 c = [=](f3 p, f3 n) {
        bool in = half && simd_dot(n, V(p.x, p.y * .6f, p.z)) < 0;
        f3 k = cmix(col, spot, .75f * sstep(.62f, .70f, noise(p * 9 + V(seed))));
        return in ? cmix(col, hex(0xFFF4DC), .7f) : k;
    };
    Mesh m = meshSdf(f, V(-.5f, -.6f, -.5f), V(.5f, .7f, .5f), half ? .017f : .04f,
                     [=](f3 p, f3 n) { return cmix(c(p, n), hex(0x8A7468), .30f); });
    Brushing S;
    S.seed = seed;
    S.flags = F_GLOSS;
    S.flow = [](f3 p, f3) {
        return V(-p.z, .25f, p.x);
    };
    S.br = {B_FLAT, B_CHUNK, B_STREAK};
    S.n = half ? 12000 : 3800;
    S.len = half ? .055f : .15f;
    S.wid = half ? .026f : .055f;
    S.lift = 0;
    S.val = .025f;
    S.hue = .06f;
    S.clump = .5f;
    S.color = [=](f3 p, f3 n) {
        return cmix(c(p, n), hex(0xB08A78), .25f * sat(-n.y));
    };
    paint(P, m, S);
    append(P.m, m);
    return P;
}

static Part crackPart(uint64_t seed) {
    Part P;
    P.proxy = P.under = false;
    Rng r(seed);
    for (int i = 0; i < 66; i++) {
        float a = (i / 66.f - .5f) * 2 * PI;
        auto pt = [&](float an) {
            f3 q = V(cosf(an), 0, sinf(an));
            q.y = eggZig(q);
            float rr = .372f * sqrtf(std::max(0.f, 1 - powf((q.y - .03f) / .5f, 2)));
            return V(q.x * rr * 1.02f, q.y, q.z * rr * 1.02f);
        };
        f3 p0 = pt(a), p1 = pt(a + 2 * PI / 66);
        GStroke s = mk((p0 + p1) * .5f, norm(V(p0.x, .1f, p0.z)), p1 - p0, hex(0x3A2622), simd_length(p1 - p0) * 1.5f, .020f, B_FLAT,
                       F_NOSHADOW, fabsf(a) / PI);
        s.bias = .07f;
        P.s.push_back(s);
    }
    return P;
}

static Part oneStroke(int brush, f3 col, float len, float wid, uint fl, float seed = .4f, float bend = 0) {
    Part P;
    P.proxy = P.under = false;
    GStroke s = mk(V(0), V(0, 0, 1), V(1, 0, 0), col, len, wid, brush, fl | F_TWOSIDED, seed);
    s.bend = bend;
    P.s.push_back(s);
    return P;
}
