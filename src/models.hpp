// 角色造型与骨架：鸭子一家、天鹅、母鸡、小姑娘。
#pragma once
#include "engine.hpp"

// 沿 +z 为正前方，+y 向上
struct DuckSpec {
    f3 base, light, dark, belly, cap, beak, beakTip, foot;
    float scale = 1;
    f3 bodyR = V(.45f, .42f, .56f);
    float headR = .37f;
    f3 neckBase = V(0, .22f, .28f), headOff = V(0, .40f, .12f);
    float neckR = .24f, eyeR = .128f, eyeYaw = .60f, eyePitch = .08f;
    f3 beakS = V(1.12f, 1.1f, 1.18f);
    float legH = .24f;
    float fur = 1;
    bool adult = false;
    bool ribbon = false;
    bool hen = false;
    int dens = 100;
    uint64_t seed = 1;
    float cheek = 1;
};

struct DuckModel {
    DuckSpec sp;
    int body, neck, head, beakU, beakL, wing, leg, foot, eye, eyeL, ribbon = -1, comb = -1;
};

static Part eyePart(float seed) {
    Part P;
    GStroke s = mk(V(0), V(0, 0, 1), V(1, 0, 0), V(1), 2, 2, 0, F_EYE, seed);
    s.bias = 1.1f;
    P.s.push_back(s);
    P.under = P.proxy = false;
    return P;
}

static void shrink(Part& P, float k) {
    for (auto& v : P.m.v) v.p = pf3(f3(v.p) - f3(v.n) * k);
}

static DuckModel makeDuck(Engine& E, DuckSpec sp) {
    DuckModel D;
    D.sp = sp;
    const float fu = sp.fur;
    int dn = sp.dens;
    uint fl = F_FUR | F_CLIPY;
    Rng r(sp.seed);
    auto shadeBy = [=](f3 c, f3 n) {
        return cmix(c, sp.dark, .55f * sat(-n.y * .9f + .05f));
    };
    { // 身体
        Part P;
        f3 R = sp.bodyR;
        Sdf f = [=](f3 p) {
            float d = sdEll(p, R);
            d = smin(d, sdEll(p - V(0, R.y * .18f, R.z * .42f), V(R.x * .84f, R.y * .86f, R.z * .58f)), .25f);
            float tl = sp.adult ? 1.25f : 1.0f;
            d = smin(d, sdCap(p, V(0, R.y * .25f, -R.z * .62f), V(0, R.y * (.70f), -R.z * 1.22f * tl), R.x * .42f, R.x * .10f), .22f);
            return d;
        };
        Fn3 col = [=](f3 p, f3 n) {
            float b = sstep(-.1f, .55f, -p.y / R.y + p.z / R.z * .55f);
            f3 c = cmix(sp.base, sp.belly, b * .9f);
            if (sp.adult) c = cmix(c, sp.dark, .5f * sstep(.35f, .75f, noise(p * V(9, 9, 5))) * (1 - b));
            return c;
        };
        P.m = meshSdf(f, -R * 1.9f, R * 1.9f, R.x * .085f, [=](f3 p, f3 n) { return cmix(col(p, n), sp.dark, .55f); });
        f3 nt = V(0, R.y * 1.25f, R.z * .62f);
        Fn3 flow = [=](f3 p, f3 n) {
            return norm(p - nt) + V(0, -.10f - 1.8f * sat(-n.z * 1.6f - .5f), -.35f);
        };
        Brushing S;
        S.seed = sp.seed * 10;
        S.flags = fl;
        S.flow = flow;
        S.br = {B_FUR, B_STREAK, B_FUR};
        S.lift = .20f;
        float L = R.x * .52f * fu;
        S.n = dn * 60;
        S.len = L * 1.25f;
        S.wid = L * .46f;
        S.br = {B_STREAK, B_FLAT, B_FUR};
        S.lift = .10f;
        S.color = [=](f3 p, f3 n) {
            return shadeBy(cmix(col(p, n), sp.dark, .22f), n);
        };
        S.val = .045f;
        S.hue = .14f;
        paint(P, P.m, S);
        S.n = dn * 110;
        S.len = L * 1.0f;
        S.wid = L * .22f;
        S.bias = .02f;
        S.lift = .24f;
        S.color = [=](f3 p, f3 n) {
            return shadeBy(col(p, n), n);
        };
        S.val = .055f;
        S.seed++;
        S.br = {B_FUR, B_STREAK, B_DRY};
        paint(P, P.m, S);
        S.n = dn * 150;
        S.len = L * .85f;
        S.wid = L * .075f;
        S.bias = .05f;
        S.lift = .42f;
        S.ang = .2f;
        S.color = [=](f3 p, f3 n) {
            return cmix(col(p, n), sp.light, .45f + .35f * noise(p * 11));
        };
        S.mask = [=](f3 p, f3 n) {
            return (.10f + .75f * sat(n.y * .7f + .5f)) * sstep(.42f, .60f, noise(p * 5.5f + V(7)));
        };
        S.seed++;
        paint(P, P.m, S);
        shrink(P, R.x * .10f);
        D.body = E.add(P);
    }
    { // 脖子段：多段重叠成连续曲线
        Part P;
        float R = sp.neckR;
        P.m = sphereMesh(V(0), V(R, R * .9f, R), 16, 10, cmix(sp.base, sp.dark, .5f));
        Brushing S;
        S.seed = sp.seed * 10 + 3;
        S.flags = fl;
        S.flow = [](f3 p, f3 n) {
            return V(0, -1, -.15f);
        };
        S.br = {B_FUR, B_STREAK};
        S.n = dn * 12;
        S.len = R * .85f * fu;
        S.wid = R * .24f;
        S.lift = .22f;
        S.val = .09f;
        S.hue = .15f;
        f3 nc = sp.adult ? sp.cap : sp.base;
        S.color = [=](f3 p, f3 n) {
            return cmix(nc, sp.belly, .5f * sat(n.z));
        };
        paint(P, P.m, S);
        S.n = dn * 5;
        S.wid *= .6f;
        S.bias = .03f;
        S.lift = .45f;
        S.color = [=](f3 p, f3 n) {
            return cmix(nc, sp.light, .6f);
        };
        paint(P, P.m, S);
        D.neck = E.add(P);
    }
    f3 bk = V(0, -.20f * sp.headR, .93f * sp.headR);
    { // 头
        Part P;
        float R = sp.headR;
        Sdf f = [=](f3 p) {
            float d = sdEll(p, V(R, R * .97f, R));
            d = smin(d, sdEll(V(fabsf(p.x), p.y, p.z) - V(R * .40f, -R * .30f, R * .30f), V(R * .60f, R * .56f, R * .58f)), R * .45f);
            return d;
        };
        f3 eyeP = V(sinf(sp.eyeYaw) * cosf(sp.eyePitch), sinf(sp.eyePitch), cosf(sp.eyeYaw) * cosf(sp.eyePitch)) * R;
        float er = sp.eyeR;
        Fn3 col = [=](f3 p, f3 n) {
            f3 q = p / R;
            f3 c = sp.base;
            c = cmix(c, sp.cap, .85f * sstep(.10f, .75f, q.y - q.z * .28f + (noise(p * (9 / R * .3f)) - .5f) * .4f));
            float de = simd_length(V(fabsf(p.x), p.y, p.z) - eyeP) / er;
            c = cmix(c, sp.belly, .75f * (1 - sstep(1.1f, 2.3f, de)) + .6f * sat(-q.y * 1.2f - .1f));
            float ck = simd_length((V(fabsf(p.x), p.y, p.z) - V(R * .62f, -R * .30f, R * .72f)) / R);
            c = cmix(c, hex(0xF2917E), .30f * sp.cheek * (1 - sstep(.08f, .34f, ck)));
            return c;
        };
        P.m = meshSdf(f, V(-R * 1.35f), V(R * 1.35f), R * .10f, [=](f3 p, f3 n) { return cmix(col(p, n), sp.dark, .5f); });
        Fn3 flow = [=](f3 p, f3 n) {
            f3 d = p - bk * 1.02f;
            return norm(d) + V(0, -.12f - 2.2f * sstep(.15f, -.75f, p.z / R), 0);
        };
        Fn1 size = [=](f3 p, f3 n) {
            float de = simd_length(V(fabsf(p.x), p.y, p.z) - eyeP) / er, db = simd_length(p - bk) / R;
            return std::min(mixf(.50f, 1.f, sstep(1.0f, 2.8f, de)), mixf(.42f, 1.f, sstep(.15f, .9f, db)));
        };
        Fn1 mask = [=](f3 p, f3 n) {
            float de = simd_length(V(fabsf(p.x), p.y, p.z) - eyeP) / er;
            return de < .80f ? 0.f : 1.f;
        };
        Brushing S;
        S.seed = sp.seed * 10 + 5;
        S.flags = fl;
        S.flow = flow;
        S.size = size;
        S.mask = mask;
        S.br = {B_FUR, B_STREAK, B_FUR};
        float L = R * .50f * fu;
        S.clumpF = 9;
        S.n = dn * 75;
        S.len = L * 1.1f;
        S.wid = L * .40f;
        S.br = {B_STREAK, B_FLAT, B_FUR};
        S.lift = .08f;
        S.color = [=](f3 p, f3 n) {
            return shadeBy(cmix(col(p, n), sp.dark, .15f), n);
        };
        S.val = .04f;
        S.hue = .12f;
        paint(P, P.m, S);
        S.n = dn * 150;
        S.len = L * .82f;
        S.wid = L * .17f;
        S.lift = .20f;
        S.bias = .015f;
        S.color = [=](f3 p, f3 n) {
            return shadeBy(col(p, n), n);
        };
        S.val = .05f;
        S.seed++;
        S.br = {B_FUR, B_STREAK, B_DRY};
        paint(P, P.m, S);
        S.n = dn * 190;
        S.len = L * .72f;
        S.wid = L * .060f;
        S.lift = .38f;
        S.bias = .035f;
        S.ang = .18f;
        S.color = [=](f3 p, f3 n) {
            return cmix(col(p, n), sp.light, .40f + .35f * noise(p * 13));
        };
        S.seed++;
        S.mask = [=](f3 p, f3 n) {
            return mask(p, n) * (.12f + .70f * sat(n.y * .7f + .5f)) * sstep(.40f, .60f, noise(p * 8.f + V(3)));
        };
        paint(P, P.m, S);
        // 头顶呆毛
        for (int i = 0; i < 16; i++) {
            f3 p = V(r.g() * .10f, .93f, -.05f + r.g() * .12f) * R;
            f3 d = norm(V(r.g() * .5f, 1, -.45f + r.g() * .4f));
            float l = R * r.r(.30f, .52f) * fu;
            GStroke s = mk(p + d * l * .4f, norm(p), d, jitter(cmix(sp.cap, sp.light, r.f() * .5f), r, .08f, .1f), l, R * .10f, B_FUR,
                           fl | F_TWOSIDED, r.f());
            s.bend = .12f;
            s.wind = .10f;
            s.bias = .02f;
            P.s.push_back(s);
        }
        shrink(P, R * .07f);
        D.head = E.add(P);
    }
    { // 上下喙。鸭：根部高、中段内凹、前端扁平成圆铲形，嘴角微微上扬；鸡：短而尖、略带钩
        float R = sp.headR;
        f3 bs = sp.beakS * R;
        bool hen = sp.hen;
        const float LB = (hen ? .76f : .67f) * bs.z, Z0 = -.12f * bs.z;
        auto shape = [=](bool up) {
            return Loft([=](float u, float a) {
                float zc = hen ? .30f : .70f, uc = hen ? .30f : .62f, v, tp;
                if (u < uc) {
                    v = u / uc * zc;
                    tp = 1;
                } else {
                    float q = (u - uc) / (1 - uc);
                    if (hen) {
                        v = zc + (1 - zc) * q;
                        tp = powf(std::max(0.f, 1 - q), .80f);
                    } else {
                        v = zc + (1 - zc) * sinf(q * PI / 2);
                        tp = std::max(0.f, cosf(q * PI / 2));
                    }
                }
                float len = up ? 1.f : hen ? .80f : .93f, ca = cosf(a), sa = sinf(a), w, ht, hb, yc;
                if (hen) {
                    w = bs.x * .36f * tp;
                    ht = bs.y * .24f * tp;
                    hb = bs.y * .15f * tp;
                    yc = -bs.y * .20f * v * v * (up ? 1.f : .7f);
                } else {
                    w = bs.x * (.295f - .045f * expf(-powf((v - .40f) / .22f, 2)) + .040f * sstep(.40f, .80f, v)) * powf(tp, .75f);
                    ht = bs.y * (.050f + .215f * powf(1 - v, 2.1f)) * powf(tp, .6f);
                    hb = bs.y * (.105f - .050f * v) * powf(tp, .6f);
                    yc = bs.y * (-.035f + .36f * (v - .45f) * (v - .45f));
                }
                if (up)
                    hb = bs.y * .012f * tp;
                else {
                    ht = bs.y * .010f * tp;
                    w *= .86f;
                    yc -= bs.y * .012f;
                }
                float pinch = up ? .34f * (1 - v) * sat(sa) : .25f * sat(-sa);
                return V(w * spow(ca, .80f) * (1 - pinch),
                         yc + (sa > 0 ? ht * powf(sa, .92f) : -hb * powf(-sa, .92f)) - (up ? bs.y * .020f * ca * ca * tp : 0),
                         Z0 + (LB * len - Z0) * v);
            });
        };
        for (int k = 0; k < 2; k++) {
            Part P;
            bool up = k == 0;
            Loft f = shape(up);
            f3 c0 = up ? sp.beak : cmix(sp.beak, sp.dark, .22f), tip = sp.beakTip, inner = cmix(sp.beak, hex(0xF0A098), .62f) * 1.45f,
               gul = hex(0x6E2A30);
            float zc = Z0 + (LB - Z0) * .70f;
            Fn3 col = [=](f3 p, f3 n) {
                float v = p.z / LB;
                f3 c = cmix(c0, tip, .7f * sstep(.35f, .95f, v));
                if (up && !hen) {
                    float nail = simd_length(V(p.x / (.085f * bs.x), 0, (v - .95f) / .10f));
                    c = cmix(c, sp.dark, .38f * (1 - sstep(.75f, 1.05f, nail)));
                }
                c *= 1 + .55f * sat(-n.y);
                if (!hen && !up && n.y < .2f)
                    c = cmix(c, cmix(sp.belly, sp.base, .35f),
                             .85f * sstep(1.05f, .80f, fabsf(p.x) / (.21f * bs.x * std::max(.01f, 1 - v / .74f))) *
                                 sstep(.72f, .62f, v)); /* 底面补一点光，仰头时不发黑 */
                if (!hen && (up ? n.y < -.75f : n.y > .75f))
                    c = cmix(inner, c, sstep(.80f, 1.0f, simd_length(V(p.x / (.235f * bs.x), 0, (v - .40f) / .48f))));
                return c;
            };
            P.m = loft(56, 40, f, [=](f3 p, f3 n) { return cmix(col(p, n), sp.dark, .22f); });
            if (!up) {
                f3 gc = V(0, .012f * bs.y, .00f), gr = V(.225f * bs.x, .075f * bs.y, .10f * bs.z);
                append(P.m, sphereMesh(gc, gr, 18, 10, gul));
                auto c1 = col;
                col = [=](f3 p, f3 n) {
                    return simd_length((p - gc) / gr) < 1.03f ? cmix(gul, hex(0xB8585A), .4f * sat(n.z)) : c1(p, n);
                };
            } /* 喉咙，张嘴时不露绒毛 */
            Brushing S;
            S.seed = sp.seed * 10 + 7 + k;
            S.flags = F_GLOSS | F_CLIPY;
            S.flow = [=](f3 p, f3) {
                float t = hen ? 0.f : sstep(.70f, .90f, p.z / LB);
                return mixv(V(p.x * .5f / bs.x, 0, 1), norm(V(p.x > 0 ? -(p.z - zc) : p.z - zc, 0, fabsf(p.x) + 1e-4f)), t);
            };
            S.size = [=](f3 p, f3) {
                return mixf(1.f, hen ? .40f : .50f, sstep(.60f, .92f, p.z / LB));
            };
            S.br = {B_FLAT, B_CHUNK};
            S.clump = .08f;
            S.n = dn * 46;
            S.len = R * .15f;
            S.wid = R * .040f;
            S.lift = 0;
            S.ang = .08f;
            S.val = .035f;
            S.hue = .06f;
            S.color = col;
            paint(P, P.m, S);
            S.n = dn * 9;
            S.wid *= .5f;
            S.bias = .008f;
            S.mask = [](f3, f3 n) {
                return sat(n.y * 1.6f - .5f);
            };
            S.color = [=](f3 p, f3 n) {
                return cmix(col(p, n), hex(0xFFF3D8), .34f);
            };
            paint(P, P.m, S);
            if (up) {
                f3 ink = cmix(sp.dark, hex(0x2A1712), .6f);
                auto at = [=](float u, float a, f3& n) {
                    f3 p = f(u, a), du = f(u + .01f, a) - f(u - .01f, a), da = f(u, a + .03f) - f(u, a - .03f);
                    n = norm(simd_cross(da, du));
                    if (n.y < 0) n = -n;
                    return p;
                };
                for (int e = 0; e < 2; e++) {
                    f3 n;
                    f3 p = at(.30f, e ? PI * .30f : PI * .70f, n);
                    f3 q = at(.38f, e ? PI * .30f : PI * .70f, n);
                    for (int j = 0; j < 3; j++) {
                        GStroke s = mk((p + q) * .5f + n * .002f, n, q - p, ink, bs.z * .085f, bs.x * .036f, B_DAB, F_CLIPY, .2f + .3f * j);
                        s.bias = .014f;
                        P.s.push_back(s);
                    } // 鼻孔
                    for (int i = 0; i < 44; i++) {
                        float u0 = .06f + .92f * i / 44.f, u1 = u0 + .05f, a = e ? -.10f : PI + .10f;
                        f3 p0 = f(u0, a), p1 = f(std::min(1.f, u1), a);
                        if (simd_length(p1 - p0) < 1e-5f) continue;
                        f3 sd = norm(V(p0.x, .25f * bs.x, p0.z > zc ? p0.z - zc : 0));
                        GStroke s =
                            mk((p0 + p1) * .5f, sd, p1 - p0, ink, simd_length(p1 - p0) * 1.5f, R * .017f, B_STREAK, F_CLIPY, i * .37f);
                        s.bias = .010f;
                        s.c = pf3(cmix(sp.beak, ink, .62f));
                        s.bias = .02f;
                        P.s.push_back(s);
                    }
                }
            } // 嘴缝
            (up ? D.beakU : D.beakL) = E.add(P);
        }
    }
    { // 翅膀：原点在肩部，向后(-z)伸展
        Part P;
        float W = sp.adult ? sp.bodyR.z * 1.45f : sp.bodyR.z * .78f, Hh = sp.adult ? sp.bodyR.y * .62f : sp.bodyR.y * .46f;
        Sdf f = [=](f3 p) {
            return smin(sdEll(p - V(.02f, 0, -W * .30f), V(.10f * W, Hh, W * .42f)),
                        sdCap(p, V(.02f, 0, -W * .5f), V(.02f, Hh * .15f, -W * .95f), Hh * .55f, Hh * .12f), .15f);
        };
        P.m = meshSdf(f, V(-.35f * W, -Hh * 1.5f, -W * 1.3f), V(.35f * W, Hh * 1.5f, W * .35f), W * .045f,
                      [=](f3 p, f3 n) { return cmix(sp.base, sp.dark, .6f); });
        Brushing S;
        S.seed = sp.seed * 10 + 11;
        S.flags = fl;
        S.flow = [](f3 p, f3 n) {
            return V(0, -.15f, -1);
        };
        S.val = .08f;
        S.hue = .14f;
        if (!sp.adult) {
            S.br = {B_FUR};
            S.n = dn * 26;
            S.len = W * .40f * fu;
            S.wid = W * .11f;
            S.lift = .18f;
            S.color = [=](f3 p, f3 n) {
                return shadeBy(cmix(sp.base, sp.dark, .12f), n);
            };
            paint(P, P.m, S);
            S.n = dn * 14;
            S.wid *= .5f;
            S.lift = .3f;
            S.bias = .04f;
            S.color = [=](f3 p, f3 n) {
                return cmix(sp.base, sp.light, .6f);
            };
            paint(P, P.m, S);
        } else {
            S.br = {B_FEATHER};
            S.flags = F_FUR | F_CLIPY;
            for (int L = 0; L < 3; L++) {
                S.n = dn * (6 - L);
                S.len = W * (.36f - .06f * L);
                S.wid = W * .13f;
                S.lift = .07f;
                S.ang = .12f;
                S.bias = .02f * L;
                S.seed++;
                S.mask = [=](f3 p, f3 n) {
                    return sat(fabsf(n.x) * 1.5f);
                };
                S.color = [=](f3 p, f3 n) {
                    return cmix(cmix(sp.base, sp.dark, .35f * (noise(p * 8) > .5f)), sp.light, .16f * L);
                };
                paint(P, P.m, S);
            }
            S.n = dn * 5;
            S.len = W * .16f;
            S.wid = W * .016f;
            S.br = {B_LINE};
            S.bias = .07f;
            S.color = [=](f3 p, f3 n) {
                return cmix(sp.base, sp.light, .55f);
            };
            paint(P, P.m, S);
        }
        D.wing = E.add(P);
    }
    {
        Part P;
        Sdf f = [](f3 p) {
            return sdCap(p, V(0), V(0, -1, 0), .16f, .11f);
        };
        P.m = meshSdf(f, V(-.4f, -1.3f, -.4f), V(.4f, .4f, .4f), .07f, [=](f3, f3) { return cmix(sp.foot, sp.dark, .4f); });
        Brushing S;
        S.seed = sp.seed * 10 + 14;
        S.flags = F_CLIPY;
        S.flow = [](f3, f3) {
            return V(0, -1, 0);
        };
        S.br = {B_FLAT};
        S.n = dn * 3;
        S.len = .35f;
        S.wid = .12f;
        S.color = [=](f3, f3) {
            return sp.foot;
        };
        paint(P, P.m, S);
        D.leg = E.add(P);
    }
    {
        Part P;
        Sdf f = [](f3 p) {
            float d = 1e9f;
            for (int k = -1; k <= 1; k++)
                d = std::min(d, sdCap(p, V(0, 0, -.05f), V(k * .34f, -.03f, .72f - fabsf(k) * .08f), .10f, .085f));
            f3 q = p - V(0, -.02f, .36f);
            float web = std::max(fabsf(q.y) - .035f,
                                 std::max(fabsf(q.x) - (.06f + .42f * (q.z + .40f)), std::max(q.z - .27f + fabsf(q.x) * .1f, -q.z - .4f)));
            return smin(d, web, .06f);
        };
        P.m = meshSdf(f, V(-.6f, -.25f, -.3f), V(.6f, .25f, .95f), .045f, [=](f3, f3) { return cmix(sp.foot, sp.dark, .4f); });
        Brushing S;
        S.seed = sp.seed * 10 + 15;
        S.flags = F_CLIPY;
        S.flow = [](f3 p, f3) {
            return V(p.x * .8f, 0, 1);
        };
        S.br = {B_FLAT, B_CHUNK};
        S.n = dn * 9;
        S.len = .30f;
        S.wid = .10f;
        S.color = [=](f3 p, f3 n) {
            return cmix(sp.foot, V(1, .9f, .7f), .2f * (n.y > .5f && noise(p * 9) > .55f));
        };
        paint(P, P.m, S);
        D.foot = E.add(P);
    }
    D.eye = E.add(eyePart(.8f));
    D.eyeL = E.add(eyePart(.2f));
    if (sp.ribbon) {
        Part P;
        f3 c = hex(0x2E7FD0), l = hex(0x7CC4F5), dk = hex(0x174A8C);
        float R = sp.neckR * 1.12f;
        Sdf f = [=](f3 p) {
            f3 q = p;
            float ring = simd_length(f2{simd_length(f2{q.x, q.z}) - R, q.y * .75f}) - .026f;
            f3 b = (p - V(0, -.01f, R + .035f)) * 1.75f;
            float bow = std::min(sdEll(V(fabsf(b.x), b.y, b.z) - V(.17f, .05f, 0), V(.17f, .10f, .055f)), sdEll(b, V(.055f, .06f, .06f)));
            float tail = sdCap(V(fabsf(b.x), b.y, b.z), V(.03f, -.02f, 0), V(.12f, -.26f, .03f), .03f, .055f);
            return smin(ring, std::min(bow, tail) / 1.75f, .015f);
        };
        P.m = meshSdf(f, V(-R - .3f, -.45f, -R - .2f), V(R + .3f, .3f, R + .25f), .016f, [=](f3, f3) { return dk; });
        Brushing S;
        S.seed = 77;
        S.flags = F_GLOSS | F_CLIPY;
        S.flow = [](f3 p, f3 n) {
            return simd_cross(V(0, 1, 0), p) + V(p.x, 0, 0);
        };
        S.br = {B_FLAT, B_STREAK};
        S.clump = .1f;
        S.n = dn * 26;
        S.len = .085f;
        S.wid = .022f;
        S.lift = 0;
        S.color = [=](f3 p, f3 n) {
            return cmix(c, l, .7f * sat(n.y) * (noise(p * 12) > .45f));
        };
        paint(P, P.m, S);
        D.ribbon = E.add(P);
    }
    if (sp.hen) {
        Part P;
        f3 c = hex(0xD9342B);
        float R = sp.headR;
        Sdf f = [=](f3 p) {
            float d = 1e9f;
            for (int i = 0; i < 4; i++)
                d = smin(d,
                         sdEll(p - V(0, R * (1.02f + .16f * sinf(i * .9f + .6f)), R * (.52f - i * .30f)), V(R * .10f, R * .30f, R * .20f)),
                         .03f);
            for (int e = -1; e <= 1; e += 2)
                d = std::min(d, sdEll(p - V(e * R * .16f, -R * .62f, R * .95f), V(R * .12f, R * .30f, R * .13f)));
            return d;
        };
        P.m = meshSdf(f, V(-R * .6f, -R * 1.2f, -R), V(R * .6f, R * 1.7f, R * 1.4f), R * .06f, [=](f3, f3) { return c * .4f; });
        Brushing S;
        S.seed = 5;
        S.flags = 0;
        S.flow = [](f3, f3) {
            return V(0, 1, .2f);
        };
        S.br = {B_CHUNK, B_FLAT};
        S.n = dn * 14;
        S.len = R * .24f;
        S.wid = R * .09f;
        S.lift = .02f;
        S.color = [=](f3 p, f3) {
            return cmix(c, hex(0xFF8A5C), .3f * noise(p * 14));
        };
        paint(P, P.m, S);
        D.comb = E.add(P);
    }
    return D;
}

struct DuckPose {
    uint fl = 0;
    float hug = 0; // 左翅向前环抱
    f3 pos = V(0);
    float yaw = 0, pitch = 0, roll = 0, s = 1;
    float hy = 0, hp = 0, hr = 0;
    f3 hOff = V(0); // 头部朝向与位移
    float beak = 0, blink = 0, lx = 0, ly = 0, mood = 0, squash = 0, breath = 0;
    float wl = 0, wr = 0, wf = 0; // 翅膀张开与拍动
    float walk = 0, walkAmp = 0;
    bool sit = false, swim = false;
    float alpha = 1;
    f3 tint = V(1);
    float morph = 0;
    bool legs = true;
    float sink = 0;
};

static f3 emitDuck(Frame& F, const DuckModel& D, const DuckPose& P) {
    const DuckSpec& S = D.sp;
    float k = S.scale * P.s;
    float bob = P.walkAmp * fabsf(sinf(P.walk)) * .05f, sway = P.walkAmp * sinf(P.walk) * .10f;
    float lh = (P.sit || P.swim) ? .02f : S.legH;
    f4 mp4 = {P.morph, 0, 0, 0};
    f3 pos = P.pos;
    if (P.swim) pos.y -= (S.bodyR.y * .42f + P.sink) * k;
    m4 root = mT(pos) * mRy(P.yaw) * mS(k);
    m4 rb = root * mT(V(0, lh + S.bodyR.y * .92f + bob, 0)) * mRz(sway + P.roll) * mRx(P.pitch);
    float sq = 1 - P.squash, br = 1 + P.breath * .02f;
    m4 bm = rb * mS(V(br / sqrtf(sq), sq * br, br / sqrtf(sq)));
    auto put = [&](int part, const m4& M, uint fl = 0) {
        F.add(part, M, P.tint, P.alpha, mp4, fl | P.fl, !(P.fl & F_ONLYREF));
    };
    put(D.body, bm);
    f3 nb = mp(bm, S.neckBase);
    f3 hc = mp(rb, S.neckBase + S.headOff + P.hOff);
    m4 hR = mRy(P.yaw + P.hy) * mRx(P.hp - P.pitch * 0) * mRz(P.hr + sway * -.5f);
    f3 zdir = mv(mRy(P.yaw), V(0, 0, 1));
    f3 c1 = nb + mv(rb, V(0, simd_length(S.headOff) * .5f, .02f));
    int nn = S.adult ? 9 : 4;
    for (int i = 0; i < nn; i++) {
        float u = (i + .35f) / nn;
        f3 p = mixv(mixv(nb, c1, u), mixv(c1, hc, u), u), d = norm(mixv(c1 - nb, hc - c1, u));
        float rs = mixf(1.16f, .82f, u);
        put(D.neck, mLook(p, simd_cross(norm(simd_cross(d, zdir) + V(1e-4f)), d) * -1.f, d) * mRy(.45f * sinf(i * 2.4f)) * mS(k * rs));
    }
    if (D.ribbon >= 0) {
        float u = .42f;
        f3 p = mixv(mixv(nb, c1, u), mixv(c1, hc, u), u);
        put(D.ribbon, mT(p) * mRy(P.yaw + P.hy * .4f) * mS(k));
    }
    m4 hm = mT(hc) * hR * mS(k);
    put(D.head, hm);
    if (D.comb >= 0) put(D.comb, hm);
    f3 bk = V(0, -.20f * S.headR, .93f * S.headR);
    put(D.beakU, hm * mT(bk) * mRx(-P.beak * .22f));
    put(D.beakL, hm * mT(bk) * mRx(P.beak * .42f));
    float er = S.eyeR * S.headR / .37f * (S.adult ? 1 : 1);
    for (int e = -1; e <= 1; e += 2) {
        f3 d = V(e * sinf(S.eyeYaw) * cosf(S.eyePitch), sinf(S.eyePitch), cosf(S.eyeYaw) * cosf(S.eyePitch));
        m4 em = hm * mLook(d * (S.headR * 1.015f), d, V(0, 1, 0)) * mS(V(S.eyeR, S.eyeR * 1.08f, S.eyeR));
        Inst I;
        I.part = e > 0 ? D.eye : D.eyeL;
        I.M = em;
        I.shadow = false;
        I.tint = cmix(S.base, S.belly, .5f) * 1.15f * P.tint;
        I.alpha = P.alpha * (1 - sstep(.25f, .55f, P.morph));
        I.flags = P.fl;
        I.prm = f4{P.blink, P.lx, P.ly, P.mood};
        F.dyn.push_back(I);
    }
    (void)er;
    for (int e = -1; e <= 1; e += 2) {
        float open = (e < 0 ? P.wr : P.wl) + P.wf * .0f;
        float flap = P.wf;
        m4 wm = bm * mT(V(e * S.bodyR.x * (S.adult ? .80f : .86f), S.bodyR.y * .30f, S.bodyR.z * (S.adult ? .42f : .24f))) *
                mRz(e * mixf(open * 1.35f + flap, .22f, e > 0 ? P.hug : 0)) * mRy(-e * mixf(.10f + open * .75f, 2.05f, e > 0 ? P.hug : 0)) *
                mRx(-.10f) * mS(V((float)e, 1, 1));
        put(D.wing, wm);
    }
    if (P.legs && !P.sit && !P.swim)
        for (int e = -1; e <= 1; e += 2) {
            float ph = P.walk + (e > 0 ? 0 : PI);
            float lift = P.walkAmp * std::max(0.f, sinf(ph)) * .13f, fz = -P.walkAmp * cosf(ph) * .17f; /* 抬起时向前迈、踩地时向后蹬 */
            f3 hip = V(e * S.bodyR.x * .46f, lh + S.bodyR.y * .28f, -.02f), ft = V(e * S.bodyR.x * .50f, .05f + lift, fz);
            f3 h = mp(root, hip), a = mp(root, ft);
            f3 d = a - h;
            m4 lm = mLook(h, simd_cross(norm(simd_cross(d, zdir)), d), -d);
            lm = lm * mS(V(k * .42f, simd_length(d), k * .42f));
            put(D.leg, lm);
            float fs = k * (S.adult ? .44f : .40f);
            put(D.foot, mT(a) * mRy(P.yaw - e * -.22f) * mRx(P.walkAmp * std::max(0.f, sinf(ph)) * .6f) * mS(fs));
        }
    return hc;
}

static DuckSpec specYellow(uint64_t seed) {
    DuckSpec s;
    s.base = hex(0xFBC52E);
    s.light = hex(0xFFF0A8);
    s.dark = hex(0xC46A1C);
    s.belly = hex(0xFFE27A);
    s.cap = hex(0xF7B321);
    s.beak = hex(0xF08A24);
    s.beakTip = hex(0xE67A1E);
    s.foot = hex(0xEE8A2A);
    s.seed = seed;
    s.scale = .82f;
    return s;
}

static DuckSpec specGrey() {
    DuckSpec s;
    s.base = hex(0xA8A2B0);
    s.light = hex(0xECE6E2);
    s.dark = hex(0x605A80);
    s.belly = hex(0xCFC8C8);
    s.cap = hex(0x837C92);
    s.beak = hex(0x7D7688);
    s.beakTip = hex(0x5E586C);
    s.foot = hex(0x56505A);
    s.seed = 42;
    s.scale = 1.08f;
    s.headOff = V(0, .45f, .13f);
    s.dens = 130;
    return s;
}

static DuckSpec specMother() {
    DuckSpec s;
    s.base = hex(0x9A5C33);
    s.light = hex(0xE0AE78);
    s.dark = hex(0x4E2A22);
    s.belly = hex(0xF0DDB8);
    s.cap = hex(0x7E4526);
    s.beak = hex(0xF39A2B);
    s.beakTip = hex(0xE98A20);
    s.foot = hex(0xEE8A2A);
    s.seed = 7;
    s.scale = 1.5f;
    s.bodyR = V(.46f, .42f, .68f);
    s.headR = .30f;
    s.neckBase = V(0, .24f, .46f);
    s.headOff = V(0, .62f, .12f);
    s.neckR = .19f;
    s.eyeR = .092f;
    s.eyeYaw = .68f;
    s.eyePitch = .14f;
    s.beakS = V(1.05f, 1.1f, 1.45f);
    s.legH = .26f;
    s.fur = .72f;
    s.adult = true;
    s.ribbon = true;
    s.dens = 130;
    s.cheek = .7f;
    return s;
}

static DuckSpec specHen(int v) {
    DuckSpec s = specMother();
    s.ribbon = false;
    s.hen = true;
    s.seed = 90 + v;
    if (v == 0) {
        s.base = hex(0xE8DCC8);
        s.light = hex(0xFFF8EA);
        s.dark = hex(0x8B7A86);
        s.belly = hex(0xF7EFE0);
        s.cap = hex(0xE6D8C0);
    } else {
        s.base = hex(0xB4532A);
        s.light = hex(0xF0A45C);
        s.dark = hex(0x4E2028);
        s.belly = hex(0xD98A4C);
        s.cap = hex(0xC8642E);
    }
    s.beak = hex(0xF2B63C);
    s.beakTip = hex(0xD9962A);
    s.beakS = V(.62f, 1.25f, .85f);
    s.bodyR = V(.50f, .52f, .58f);
    s.neckBase = V(0, .30f, .36f);
    s.headOff = V(0, .62f, .10f);
    s.headR = .27f;
    s.eyeR = .085f;
    s.neckR = .24f;
    s.legH = .42f;
    s.scale = 1.55f;
    return s;
}

// ---------- 天鹅 ----------
struct SwanModel {
    int fold, body, neck, head, beak, beakL, leg, foot, eye, eyeL, tuft, fPrim, fSec, fCov, arm;
    f3 lid;
};

static Part featherPart(float L, float W, f3 base, f3 shade, f3 light, uint64_t seed) { // 一根羽毛：羽片由多笔叠成，羽轴提亮
    Part P;
    Rng r(seed);
    int N = 5;
    for (int j = 0; j <= N; j++)
        for (int e = 0; e < 2; e++) {
            float u = j / float(N);
            MeshV v;
            v.p = V((e ? 1 : -1) * W * .40f * powf(1 - u * .8f, .4f) * std::min(1.f, .18f + u * 3.2f), 0, -L * (.03f + u * .90f));
            v.n = V(0, 1, 0);
            v.c = cmix(base, shade, .45f) * 1.75f;
            P.m.v.push_back(v);
        }
    for (int j = 0; j < N; j++) {
        uint32_t a = j * 2;
        for (uint32_t k : {a, a + 1, a + 2, a + 2, a + 1, a + 3}) P.m.i.push_back(k);
    }
    auto put = [&](float x, float z, float ang, float l, float w, f3 c, int b, float bias) {
        f3 t = V(sinf(ang), 0, -cosf(ang));
        GStroke s = mk(V(x, .004f, z) + t * l * .5f, V(0, 1, 0), t, jitter(c, r, .03f, .10f), l, w, b,
                       F_FUR | F_TWOSIDED | F_FEATHER | F_CLIPY, r.f());
        s.bias = bias;
        s.bend = .03f;
        P.s.push_back(s);
    };
    put(0, 0, 0, L * 1.02f, W * 1.02f, cmix(base, shade, .35f), B_FEATHER, 0);
    put(W * .03f, 0, .015f, L * .98f, W * .90f, base, B_FEATHER, .006f);
    for (int i = 0; i < 7; i++) {
        float u = r.r(.05f, .7f), sd = r.f() < .5f ? -1 : 1;
        put(sd * W * .10f, -L * u, sd * .30f, L * .28f, W * .20f, cmix(base, r.f() < .4f ? shade : light, .45f), B_STREAK, .012f);
    }
    put(0, -L * .02f, 0, L * .86f, W * .07f, light, B_LINE, .018f);
    return P;
}

static SwanModel makeSwan(Engine& E, bool young) {
    SwanModel D;
    f3 base = hex(0xDEDAE0), light = hex(0xF4F0EC), dark = hex(0x767EBE), mid = hex(0xB2B7DA);
    int dn = 150;
    uint fl = F_FUR | F_CLIPY;
    D.lid = hex(0xE4DEE0);
    auto sh = [=](f3 c, f3 n) {
        return cmix(c, mid, .6f * sat(-n.y + .1f));
    };
    {
        Part P;
        f3 R = V(.62f, .55f, 1.12f);
        Sdf f = [=](f3 p) {
            float d = sdEll(p, R);
            d = smin(d, sdEll(p - V(0, .10f, .62f), V(.48f, .48f, .56f)), .3f);
            d = smin(d, sdCap(p, V(0, .16f, -.72f), V(0, .52f, -1.62f), .32f, .05f), .3f);
            return d;
        };
        P.m = meshSdf(f, V(-1, -.9f, -1.9f), V(1, 1.1f, 1.5f), .07f, [=](f3, f3 n) { return cmix(base, dark, .55f); });
        f3 nt = V(0, .9f, 1.15f);
        Brushing S;
        S.seed = 501;
        S.flags = fl;
        S.flow = [=](f3 p, f3) {
            return norm(p - nt) + V(0, 0, -.7f);
        };
        S.clump = .35f;
        S.clumpF = 4;
        S.br = {B_STREAK, B_FLAT};
        S.n = dn * 60;
        S.len = .30f;
        S.wid = .10f;
        S.lift = .06f;
        S.val = .025f;
        S.hue = .25f;
        S.color = [=](f3 p, f3 n) {
            return sh(cmix(base, mid, .35f), n);
        };
        paint(P, P.m, S);
        S.n = dn * 70;
        S.len = .24f;
        S.wid = .07f;
        S.br = {B_FEATHER, B_FUR, B_STREAK};
        S.lift = .12f;
        S.bias = .02f;
        S.color = [=](f3 p, f3 n) {
            return sh(base, n);
        };
        S.seed++;
        paint(P, P.m, S);
        S.n = dn * 60;
        S.len = .20f;
        S.wid = .022f;
        S.br = {B_FUR};
        S.lift = .25f;
        S.bias = .04f;
        S.color = [=](f3 p, f3 n) {
            return cmix(light, mid, .5f * (noise(p * 6) > .55f));
        };
        S.mask = [](f3 p, f3 n) {
            return sstep(.42f, .6f, noise(p * 4));
        };
        S.seed++;
        paint(P, P.m, S);
        for (auto& s : P.s) {
            f3 p = f3(s.p), n = f3(s.n);
            float k = sstep(-1.05f, -1.45f, p.z);
            if (k > 0) s.n = pf3(norm(n + V(0, 1.5f * k * sat(.75f - n.y), 0)));
        }
        shrink(P, .03f);
        D.body = E.add(P);
    }
    {
        Part P;
        P.m = sphereMesh(V(0), V(1, .9f, 1), 18, 12, cmix(base, dark, .5f));
        Brushing S;
        S.seed = 511;
        S.flags = fl;
        S.flow = [](f3, f3) {
            return V(0, -1, 0);
        };
        S.clump = .25f;
        S.clumpF = 2;
        S.br = {B_FUR, B_STREAK};
        S.n = 420;
        S.len = 1.15f;
        S.wid = .34f;
        S.lift = .10f;
        S.val = .025f;
        S.hue = .2f;
        S.color = [=](f3 p, f3 n) {
            return cmix(base, mid, .30f * noise(p * 2));
        };
        paint(P, P.m, S);
        S.n = 240;
        S.wid = .10f;
        S.len = .9f;
        S.lift = .24f;
        S.bias = .05f;
        S.color = [=](f3, f3) {
            return light;
        };
        paint(P, P.m, S);
        D.neck = E.add(P);
    }
    {
        Part P;
        Sdf f = [=](f3 p) {
            return smin(sdEll(p, V(.185f, .180f, .235f)), sdEll(p - V(0, -.035f, .15f), V(.125f, .12f, .19f)), .1f);
        };
        P.m = meshSdf(f, V(-.3f), V(.3f, .3f, .45f), .022f, [=](f3, f3) { return cmix(base, dark, .45f); });
        f3 bk = V(0, -.04f, .30f), ey = V(.140f, .062f, .128f);
        auto lore = [=](f3 p) {
            return 0.f * p.z;
        }; // 黑色只留在喙的根部
        Fn3 col = [=](f3 p, f3 n) {
            float ck = simd_length(V(fabsf(p.x), p.y, p.z) - V(.14f, -.05f, .17f));
            f3 c = cmix(sh(light, n), hex(0xF59A8C), .55f * (1 - sstep(.015f, .075f, ck)));
            return cmix(c, hex(0x1E1A20), lore(p));
        };
        Brushing S;
        S.seed = 521;
        S.flags = fl;
        S.flow = [=](f3 p, f3) {
            return p - bk;
        };
        S.mask = [=](f3 p, f3) {
            return simd_length(V(fabsf(p.x), p.y, p.z) - ey) < .078f ? 0.f : 1.f;
        };
        S.clump = .3f;
        S.clumpF = 12;
        S.br = {B_FUR, B_STREAK};
        S.n = dn * 40;
        S.len = .11f;
        S.wid = .030f;
        S.lift = .10f;
        S.val = .03f;
        S.hue = .15f;
        S.color = col;
        paint(P, P.m, S);
        S.n = dn * 30;
        S.len = .08f;
        S.wid = .009f;
        S.lift = .25f;
        S.bias = .012f;
        S.color = [=](f3 p, f3 n) {
            return cmix(col(p, n), light, .6f * (1 - lore(p)));
        };
        paint(P, P.m, S);
        D.head = E.add(P);
    }
    { // 喙：根部高、与额头相接，中段内凹，往前压扁；根部黑瘤、边缘黑线、喙尖黑甲
        f3 o = hex(0xEE7420), bl = hex(0x211C22);
        const float LB = .385f, Z0 = -.06f;
        auto shape = [=](bool up) {
            return Loft([=](float u, float a) {
                const float zc = .80f, uc = .70f;
                float v, tp;
                if (u < uc) {
                    v = u / uc * zc;
                    tp = 1;
                } else {
                    float q = (u - uc) / (1 - uc);
                    v = zc + (1 - zc) * sinf(q * PI / 2);
                    tp = std::max(0.f, cosf(q * PI / 2));
                }
                float w = (.084f - .030f * sstep(0, .60f, v) + .008f * sstep(.60f, .85f, v)) * powf(tp, .75f),
                      ht = (.026f + .080f * powf(1 - v, 1.9f)) * powf(tp, .6f), hb = (.034f - .014f * v) * powf(tp, .6f),
                      yc = -.016f - .016f * v - .014f * v * v + .030f * powf(1 - v, 4), ca = cosf(a), sa = sinf(a);
                if (up)
                    hb = .003f * tp;
                else {
                    ht = .002f * tp;
                    w *= .86f;
                    yc -= .003f;
                }
                float pinch = up ? (.42f - .22f * v) * sat(sa) : .30f * sat(-sa);
                return V(w * spow(ca, .80f) * (1 - pinch),
                         yc + (sa > 0 ? ht * powf(sa, .92f) : -hb * powf(-sa, .92f)) - (up ? .005f * ca * ca * tp : 0),
                         Z0 + (LB * (up ? 1.f : .955f) - Z0) * v);
            });
        };
        for (int k = 0; k < 2; k++) {
            Part P;
            bool up = k == 0;
            Loft f = shape(up);
            f3 inner = hex(0xC9605A);
            float zc = Z0 + (LB - Z0) * .80f;
            Fn3 col = [=](f3 p, f3 n) {
                if (up ? n.y < -.75f : n.y > .75f) return inner;
                f3 c = cmix(cmix(o, hex(0xC9521A), .45f * sstep(.0f, -.05f, p.y)), hex(0xFFAE58), .45f * sat(n.y - .35f));
                float nail = simd_length(V(p.x / .026f, 0, (p.z - LB * .965f) / .034f));
                c = cmix(c, bl, 1 - sstep(.80f, 1.05f, nail));
                c = cmix(c, bl, sstep(.050f, .036f, p.z - .42f * p.y));
                return c;
            };
            P.m = loft(64, 44, f, [=](f3 p, f3 n) { return cmix(col(p, n), bl, .25f); });
            if (up) {
                Mesh kb = sphereMesh(V(0, .062f, .018f), V(.031f, .032f, .044f), 20, 14, bl);
                append(P.m, kb);
                auto c1 = col;
                col = [=](f3 p, f3 n) {
                    return simd_length((p - V(0, .062f, .018f)) / V(.031f, .032f, .044f)) < 1.04f ? cmix(bl, hex(0x5A5468), .5f * sat(n.y))
                                                                                                  : c1(p, n);
                };
            }
            Brushing S;
            S.seed = 531 + k;
            S.flags = F_GLOSS | F_CLIPY;
            S.flow = [=](f3 p, f3) {
                float t = sstep(.80f, .95f, p.z / LB);
                return mixv(V(0, 0, 1), norm(V(p.x > 0 ? -(p.z - zc) : p.z - zc, 0, fabsf(p.x) + 1e-4f)), t);
            };
            S.size = [=](f3 p, f3) {
                return std::min(mixf(1.f, .40f, sstep(.72f, .95f, p.z / LB)), mixf(.55f, 1.f, sstep(.03f, .10f, p.z)));
            };
            S.clump = .06f;
            S.br = {B_FLAT, B_CHUNK};
            S.n = dn * 56;
            S.len = .042f;
            S.wid = .011f;
            S.lift = 0;
            S.ang = .07f;
            S.val = .03f;
            S.hue = .05f;
            S.color = col;
            paint(P, P.m, S);
            if (up)
                for (int e = 0; e < 2; e++) {
                    float a = e ? PI * .27f : PI * .73f;
                    f3 p = f(.36f, a), q = f(.46f, a), da = f(.41f, a + .03f) - f(.41f, a - .03f), n = norm(simd_cross(da, q - p));
                    if (n.y < 0) n = -n;
                    for (int j = 0; j < 3; j++) {
                        GStroke s = mk((p + q) * .5f + n * .001f, n, q - p, bl, .046f, .0105f, B_DAB, F_CLIPY, .2f + .3f * j);
                        s.bias = .012f;
                        P.s.push_back(s);
                    }
                    for (int i = 0; i < 48; i++) {
                        float u0 = .10f + .88f * i / 48.f, r0 = e ? -.10f : PI + .10f;
                        f3 p0 = f(u0, r0), p1 = f(std::min(1.f, u0 + .045f), r0);
                        if (simd_length(p1 - p0) < 1e-5f) continue;
                        GStroke s = mk((p0 + p1) * .5f, norm(V(p0.x, .02f, p0.z > zc ? p0.z - zc : 0)), p1 - p0, bl,
                                       simd_length(p1 - p0) * 1.5f, .0085f, B_FLAT, F_CLIPY, i * .37f);
                        s.bias = .022f;
                        P.s.push_back(s);
                    }
                }
            (up ? D.beak : D.beakL) = E.add(P);
        }
    }
    { // 腿：深灰细腿；脚：三趾带蹼，趾骨深、蹼面浅
        f3 lc = hex(0x6B6078), lt = hex(0xA99DB2), dk = hex(0x352D42);
        Part P;
        Sdf f = [](f3 p) {
            return std::min(sdCap(p, V(0), V(0, -1, 0), .13f, .105f), sdEll(p, V(.17f, .10f, .17f)));
        };
        P.m = meshSdf(f, V(-.4f, -1.3f, -.4f), V(.4f, .4f, .4f), .05f, [=](f3, f3) { return cmix(lc, dk, .5f); });
        Brushing S;
        S.seed = 571;
        S.flags = F_CLIPY;
        S.flow = [](f3, f3) {
            return V(0, -1, 0);
        };
        S.br = {B_FLAT, B_STREAK};
        S.n = 700;
        S.len = .26f;
        S.wid = .07f;
        S.val = .06f;
        S.color = [=](f3 p, f3 n) {
            return cmix(lc, lt, .5f * (noise(p * V(6, 14, 6)) > .55f));
        };
        paint(P, P.m, S);
        D.leg = E.add(P);
        Part Q;
        auto toe = [](f3 p) {
            float d = 1e9f;
            for (int k = -1; k <= 1; k++)
                d = std::min(d, sdCap(p, V(0, 0, -.04f), V(k * .36f, -.02f, .80f - fabsf(k) * .10f), .075f, .050f));
            return std::min(d, sdCap(p, V(0, .02f, -.02f), V(0, .05f, -.20f), .055f, .03f));
        };
        Sdf g = [=](f3 p) {
            f3 q = p - V(0, -.02f, .36f);
            float edge = .33f - fabsf(q.x) * .15f - .05f * cosf(q.x * 17.5f);
            float web =
                std::max(fabsf(q.y) - .018f, std::max(fabsf(q.x) - (.05f + .46f * (q.z + .38f)), std::max(q.z - edge, -q.z - .38f)));
            return smin(toe(p), web, .035f);
        };
        Fn3 col = [=](f3 p, f3 n) {
            float t = 1 - sstep(.00f, .05f, toe(p));
            f3 c = cmix(cmix(lc, lt, .55f), lc, t);
            return cmix(c, lt, .35f * t * (n.y > .4f && noise(p * 12) > .5f));
        };
        Q.m = meshSdf(g, V(-.6f, -.25f, -.35f), V(.6f, .25f, 1.0f), .030f, [=](f3 p, f3 n) { return cmix(col(p, n), dk, .4f); });
        Brushing T;
        T.seed = 575;
        T.flags = F_CLIPY;
        T.flow = [](f3 p, f3) {
            return V(p.x * .9f, 0, 1);
        };
        T.br = {B_FLAT, B_STREAK};
        T.n = 3600;
        T.len = .16f;
        T.wid = .040f;
        T.lift = 0;
        T.val = .05f;
        T.hue = .06f;
        T.color = col;
        paint(Q, Q.m, T);
        D.foot = E.add(Q);
    }
    D.eye = E.add(eyePart(.8f));
    D.eyeL = E.add(eyePart(.2f));
    D.tuft = -1;
    if (young) {
        Part P;
        P.under = P.proxy = false;
        Rng r(5);
        for (int i = 0; i < 22; i++) {
            f3 d = norm(V(r.g() * .55f, 1, -.55f + r.g() * .4f));
            float l = r.r(.11f, .19f);
            GStroke s = mk(V(r.g() * .04f, .165f, -.03f + r.g() * .05f) + d * l * .42f, V(0, .6f, .8f), d,
                           jitter(cmix(hex(0xB9B1BE), light, r.f() * .7f), r, .05f, .1f), l, .035f, B_FUR, fl | F_TWOSIDED, r.f());
            s.bend = .14f;
            s.wind = .06f;
            s.bias = .02f;
            P.s.push_back(s);
        }
        D.tuft = E.add(P);
    }
    {
        Part P;
        Sdf f = [](f3 p) {
            float u = sat(-p.z / 1.95f);
            return smin(sdEll(p - V(0, 0, -.58f), V(.17f, .40f, .80f)), sdCap(p, V(.02f, .02f, -.75f), V(-.06f, .20f, -1.95f), .26f, .05f),
                        .22f) +
                   0 * u;
        };
        P.m = meshSdf(f, V(-.5f, -.7f, -2.2f), V(.5f, .7f, .5f), .06f, [=](f3, f3) { return cmix(base, dark, .5f); });
        Brushing S;
        S.seed = 561;
        S.flags = F_FUR | F_CLIPY;
        S.flow = [](f3 p, f3) {
            return V(0, .10f + p.y * .35f, -1);
        };
        S.val = .025f;
        S.hue = .2f;
        S.clump = .2f;
        S.br = {B_FEATHER};
        S.ang = .10f;
        S.lift = .05f;
        for (int L = 0; L < 3; L++) {
            S.n = 520 - 60 * L;
            S.len = L == 0 ? .78f : L == 1 ? .50f : .30f;
            S.wid = L == 0 ? .19f : L == 1 ? .16f : .13f;
            S.bias = .02f + .025f * L;
            S.seed++;
            S.mask = [=](f3 p, f3 n) {
                return (L == 0   ? sat(fabsf(n.x) * 1.6f)
                        : L == 1 ? sstep(-1.35f, -.85f, p.z)
                                 : sstep(-.75f, -.35f, p.z)) *
                       sstep(.62f, .30f, n.z);
            };
            S.color = [=](f3 p, f3 n) {
                return cmix(cmix(base, mid, .45f * noise(p * 5) + .25f * sat(-n.y)), light, .25f * L);
            };
            paint(P, P.m, S);
        }
        S.n = 260;
        S.len = .34f;
        S.wid = .012f;
        S.br = {B_LINE};
        S.bias = .05f;
        S.mask = [](f3 p, f3 n) {
            return sat(fabsf(n.x) * 2.f - .6f) * sstep(.35f, .10f, n.z);
        };
        S.color = [=](f3, f3) {
            return cmix(mid, base, .25f);
        };
        paint(P, P.m, S);
        shrink(P, .035f);
        D.fold = E.add(P);
    }
    D.fPrim = E.add(featherPart(1.55f, .26f, base, mid, light, 541));
    D.fSec = E.add(featherPart(1.10f, .27f, base, mid, light, 542));
    D.fCov = E.add(featherPart(.52f, .20f, base, mid, light, 543));
    {
        Part P;
        P.m = sphereMesh(V(0), V(.13f, .10f, .5f), 12, 10, cmix(base, dark, .4f));
        Brushing S;
        S.seed = 551;
        S.flags = fl;
        S.flow = [](f3, f3) {
            return V(-.3f, 0, -1);
        };
        S.br = {B_FEATHER, B_FUR};
        S.n = 700;
        S.len = .22f;
        S.wid = .06f;
        S.lift = .12f;
        S.val = .03f;
        S.hue = .2f;
        S.color = [=](f3, f3 n) {
            return sh(base, n);
        };
        paint(P, P.m, S);
        D.arm = E.add(P);
    }
    return D;
}

struct SwanPose {
    uint fl = 0;
    float shade = .90f;
    f3 pos = V(0);
    float yaw = 0, pitch = 0, roll = 0, s = 1;
    f3 head = V(0, 2.05f, 1.35f), n1 = V(0, .75f, .95f), n2 = V(0, .62f, -.45f);
    float hy = 0, hp = 0, hr = 0, beak = 0, blink = 0, lx = 0, ly = 0, mood = .15f;
    float open = 0, flap = 0, flap2 = 0, spread = 1;
    bool swim = true;
    float alpha = 1;
    f3 tint = V(1);
    float rise = 0;
    float legs = 0, run = 0, runAmp = 0, tuck = 1;
}; // legs：是否画腿脚；run：蹬水相位；tuck：0 伸在身下，1 向后收到尾下

static f3 emitSwan(Frame& F, const SwanModel& D, const SwanPose& P) {
    float k = P.s;
    f3 pos = P.pos;
    if (P.swim) pos.y += (.20f + P.rise) * k;
    m4 root = mT(pos) * mRy(P.yaw) * mRz(P.roll) * mRx(P.pitch) * mS(k);
    auto put = [&](int part, const m4& M) {
        F.add(part, M, P.tint * P.shade, P.alpha, {0, 0, 0, 0}, P.fl);
    };
    put(D.body, root);
    f3 a = V(0, .30f, .95f), d = P.head, b = a + P.n1, c = d + P.n2;
    int N = 30;
    auto B = [&](float t) {
        float s = 1 - t;
        return a * (s * s * s) + b * (3 * s * s * t) + c * (3 * s * t * t) + d * (t * t * t);
    };
    for (int i = 0; i < N; i++) {
        float t = i / float(N - 1);
        f3 p = B(t), q = norm(B(std::min(1.f, t + .02f)) - B(std::max(0.f, t - .02f)));
        float r = mixf(.35f, .130f, powf(t, .42f));
        f3 z = fabsf(q.z) > .95f ? V(0, 1, 0) : V(0, 0, 1);
        put(D.neck, root * mLook(p, z - q * simd_dot(z, q), q) * mRy(i * 2.39996f) * mS(r));
    }
    m4 hm = root * mT(d + V(0, .03f, .05f)) * mRy(P.hy) * mRx(P.hp) * mRz(P.hr) * mS(1.30f);
    put(D.head, hm);
    f3 bq = V(0, -.035f, .295f);
    put(D.beak, hm * mT(bq) * mRx(-P.beak * .030f));
    put(D.beakL, hm * mT(bq) * mRx(P.beak * .070f));
    if (P.legs > 0)
        for (int e = -1; e <= 1; e += 2) { // 腿脚：蹬水时抬起向前、落下向后；收起时顺着身体拖在尾下，脚掌朝上
            float ph = P.run + (e > 0 ? 0 : PI), c0 = cosf(ph), fz = P.runAmp * c0 * .42f,
                  lift = P.runAmp * std::max(0.f, -sinf(ph)) * .30f, tk = P.tuck;
            f3 hip = V(e * .27f, -.28f, -.12f), ft = V(e * .27f, -.98f + lift, .02f + fz),
               an = (hip + ft) * .5f + V(0, .06f, -.20f - .06f * c0);
            an = mixv(an, V(e * .21f, -.30f, -.80f), tk);
            ft = mixv(ft, V(e * .17f, -.10f, -1.24f), tk) + V(0, -.16f, 0) * sinf(tk * PI);
            float pt = mixf(mixf(-.10f, mixf(-.95f, .25f, .5f + .5f * c0), P.runAmp), -3.20f, tk);
            f3 z = hip - an;
            put(D.arm, root * mLook((hip + an) * .5f, z, V(0, 1, .01f)) * mS(V(1.05f, 1.25f, simd_length(z) * 1.25f)));
            f3 d2 = an - ft;
            float l2 = simd_length(d2);
            d2 /= l2;
            f3 zz = fabsf(d2.z) > .9f ? V(0, 1, 0) : V(0, 0, 1);
            put(D.leg, root * mLook(an, zz - d2 * simd_dot(zz, d2), d2) * mS(V(.44f, l2, .44f)));
            put(D.foot, root * mT(ft) * mRy(e * mixf(.16f, .05f, tk)) * mRx(-pt) * mS(V(.66f * mixf(1, .74f, tk), .66f, .66f)));
        }
    if (D.tuft >= 0) put(D.tuft, hm);
    for (int e = -1; e <= 1; e += 2) {
        f3 n = norm(V(e * .76f, .14f, .62f));
        Inst I;
        I.part = e > 0 ? D.eye : D.eyeL;
        I.M = hm * mLook(V(e * .146f, .060f, .134f), n, V(0, 1, 0)) * mS(V(.074f, .080f, .074f));
        I.shadow = false;
        I.flags = P.fl;
        I.tint = D.lid * P.tint;
        I.alpha = P.alpha;
        I.prm = f4{P.blink, P.lx, P.ly, P.mood};
        F.dyn.push_back(I);
    }
    // 翅膀：折叠时三段骨骼呈 Z 形收在体侧，展开时飞羽像扇子打开
    float o = P.open, D2R = PI / 180, wa = sstep(.07f, .30f, o), fa = 1 - sstep(.12f, .36f, o);
    if (fa > .01f)
        for (int e = -1; e <= 1; e += 2)
            F.add(D.fold,
                  root * mT(V(e * .50f, .30f, .52f)) * mRz(e * (-.16f + o * 1.2f)) * mRy(-e * (.02f + o * .9f)) * mRx(-.06f) *
                      mS(V(e * mixf(.4f, 1, fa), mixf(.45f, 1, fa), mixf(.35f, 1, fa))),
                  P.tint * P.shade, P.alpha, {0, 0, 0, 0}, P.fl);
    auto putW = [&](int part, const m4& M) {
        F.add(part, M, P.tint * P.shade, P.alpha, {0, 0, 0, 0}, P.fl);
    };
    if (wa > .01f)
        for (int e = -1; e <= 1; e += 2) {
            float roll = mixf(-62, 6, sstep(0, .7f, o)) * D2R + P.flap * o;
            f3 S = V(e * mixf(.46f, .42f, o), mixf(.44f, .42f, o), .42f);
            float t1 = mixf(84, 18, o) * D2R, t2 = mixf(-60, -20, o) * D2R, t3 = mixf(88, 14, o) * D2R;
            float L1 = mixf(.30f, .72f, o), L2 = mixf(.34f, .95f, o), L3 = mixf(.30f, .80f, o);
            auto pl = [&](f2 q, float ex, float up) {
                float c1 = cosf(roll), s1 = sinf(roll);
                float u = q.x, h = up;
                if (ex > 0) {
                    float c2 = cosf(P.flap2 * o), s2 = sinf(P.flap2 * o);
                    float x = u - ex;
                    u = ex + x * c2 - up * s2;
                    h = x * s2 + up * c2;
                }
                return S + V(e * (u * c1 - h * s1), u * s1 + h * c1, -q.y);
            };
            f2 p0{0, 0}, p1 = p0 + f2{cosf(t1), sinf(t1)} * L1, p2 = p1 + f2{cosf(t2), sinf(t2)} * L2,
                         p3 = p2 + f2{cosf(t3), sinf(t3)} * L3;
            auto feather = [&](int part, f2 at, float ang, float ex, float up, float sc, float tilt) {
                f3 A = pl(at, ex, up), Bp = pl(at + f2{cosf(ang), sinf(ang)} * .5f, ex, up - tilt * .5f),
                   C = pl(at + f2{-sinf(ang), cosf(ang)} * .3f, ex, up);
                f3 z = norm(A - Bp), x = norm(C - A), y = norm(simd_cross(z, x));
                if (simd_dot(y, pl(at, ex, up + .1f) - A) < 0) y = -y;
                m4 M = mLook(A, z, y) * mS(V(sc * mixf(.5f, 1, wa), sc, sc * mixf(.22f, 1, wa)));
                putW(part, root * M);
            };
            int nP = 10, nS = 13;
            for (int i = 0; i < nP; i++) {
                float u = i / float(nP - 1);
                f2 at = simd_mix(p2, p3, f2{u, u});
                float ang = mixf(mixf(88, 78, o), mixf(84, 14, o), powf(u, .9f)) * D2R * mixf(1, P.spread, .3f);
                feather(D.fPrim, at, ang, p2.x, -.012f * i - .02f, mixf(.72f, mixf(.84f, 1.05f, sinf(u * PI * .8f)), o), .04f + .05f * u);
            }
            for (int i = 0; i < nS; i++) {
                float u = i / float(nS - 1);
                f2 at = simd_mix(simd_mix(p0, p1, f2{.6f, .6f}), p2, f2{u, u});
                float ang = mixf(88, mixf(96, 80, u), o) * D2R;
                feather(D.fSec, at, ang, 0, .010f * (nS - i) - .01f, mixf(.92f, .95f + .1f * u, o), .05f);
            }
            for (int row = 0; row < 3; row++) {
                int nC = 15;
                for (int i = 0; i < nC; i++) {
                    float u = i / float(nC - 1);
                    f2 at =
                        u < .55f ? simd_mix(p0, p2, f2{u / .55f, u / .55f}) : simd_mix(p2, p3, f2{(u - .55f) / .45f, (u - .55f) / .45f});
                    at.y += .10f * (2 - row) * 1.5f - .03f;
                    float ang = mixf(88, u < .55f ? 88 : mixf(84, 30, (u - .55f) / .45f), o) * D2R;
                    feather(D.fCov, at, ang, u < .55f ? 0 : p2.x, .05f + .035f * row, mixf(1.25f - row * .22f, 1.3f - .24f * row, o), .06f);
                }
            }
            for (int row = 0; row < 2; row++) {
                int nC = 14;
                for (int i = 0; i < nC; i++) {
                    float u = i / float(nC - 1), v = sat((u - .55f) / .45f);
                    f2 at = u < .55f ? simd_mix(p0, p2, f2{u / .55f, u / .55f}) : simd_mix(p2, p3, f2{v, v});
                    at.y += row ? -.02f : .14f;
                    float ang = mixf(88, u < .55f ? 88 : mixf(84, 30, v), o) * D2R;
                    feather(D.fCov, at, ang, u < .55f ? 0 : p2.x, (u < .55f ? -.085f : -.11f - .05f * v) - .025f * row,
                            mixf(1.1f, 1.25f - .2f * row, o), .02f);
                }
            } // 翅下覆羽
            auto bone = [&](f2 u, f2 v, float exu, float exv, float w) {
                f3 A = pl(u, exu, .02f), Bb = pl(v, exv, .02f), m = (A + Bb) * .5f;
                f3 z = A - Bb;
                float l = simd_length(z);
                putW(D.arm, root * mLook(m, z, V(0, 1, .01f)) * mS(V(w, w * .62f, l * 1.18f)));
            };
            bone(p0, p1, 0, 0, 1.05f);
            bone(p1, p2, 0, 0, .92f);
            bone(p2, p3, p2.x, p2.x, .66f);
        }
    return mp(root, d);
}

// ---------- 小姑娘 ----------
struct GirlModel {
    int head, hair, hat, coat, arm, hand, eye, eyeL, boot, face, braid, scarf;
};

static void solid(Part& P, const Sdf& f, f3 lo, f3 hi, float cell, Fn3 col, f3 dark, int n, float len, float wid, Fn3 flow,
                  std::vector<int> br, uint fl, uint64_t seed, float val = .06f, float hue = .1f, float lift = .02f, float clump = .3f) {
    Mesh m = meshSdf(f, lo, hi, cell, [=](f3 p, f3 nn) { return cmix(col(p, nn), dark, .5f); });
    Brushing S;
    S.seed = seed;
    S.flags = fl;
    S.flow = flow;
    S.br = br;
    S.n = n;
    S.len = len;
    S.wid = wid;
    S.lift = lift;
    S.val = val;
    S.hue = hue;
    S.clump = clump;
    S.color = [=](f3 p, f3 nn) {
        return cmix(col(p, nn), dark, .16f + .3f * sat(-nn.y));
    };
    paint(P, m, S);
    S.n = n / 2;
    S.wid = wid * .5f;
    S.len = len * .8f;
    S.seed++;
    S.bias = .015f;
    S.color = [=](f3 p, f3 nn) {
        return cmix(col(p, nn), V(1, .95f, .85f), .22f * sat(nn.y + .4f));
    };
    S.mask = [](f3 p, f3) {
        return sstep(.4f, .6f, noise(p * 4));
    };
    paint(P, m, S);
    append(P.m, m);
}

static GirlModel makeGirl(Engine& E) {
    GirlModel G;
    f3 skin = hex(0xFBD0B4), skD = hex(0xC97F78), hair = hex(0x3A2320), hD = hex(0x1C1220), coat = hex(0x2F6B5E), cD = hex(0x14303A),
       red = hex(0xD8332E), rD = hex(0x6E1430), fur = hex(0xF3E6D2);
    {
        Part P;
        Sdf f = [](f3 p) {
            float d = sdEll(p, V(.70f, .70f, .66f));
            d = smin(d, sdEll(V(fabsf(p.x), p.y, p.z) - V(.28f, -.26f, .22f), V(.38f, .34f, .38f)), .2f);
            d = smin(d, sdEll(p - V(0, -.10f, .67f), V(.065f, .055f, .07f)), .06f);
            return d;
        };
        Fn3 col = [=](f3 p, f3) {
            float ck = simd_length(V(fabsf(p.x), p.y, p.z) - V(.42f, -.24f, .50f));
            f3 c = cmix(skin, hex(0xF0605A), .55f * (1 - sstep(.04f, .26f, ck)));
            if (simd_length(p - V(0, -.10f, .72f)) < .09f) c = cmix(c, hex(0xF0705F), .4f);
            return c;
        };
        solid(
            P, f, V(-.9f), V(.9f), .055f, col, skD, 9000, .16f, .055f, [](f3 p, f3) { return V(p.x, -.6f, 0); }, {B_FLAT, B_STREAK}, 0, 601,
            .02f, .05f);
        G.head = E.add(P);
    }
    {
        Part P;
        P.under = P.proxy = false;
        Rng r(3);
        f3 lip = hex(0xB8403C);
        for (int i = -6; i <= 6; i++) {
            float u = i / 6.f;
            f3 p = V(u * .135f, -.315f + u * u * .055f, .655f - u * u * .02f);
            GStroke s = mk(p, V(0, 0, 1), V(1, u * .8f, 0), lip, .05f, .026f, B_FLAT, F_TWOSIDED, i * .07f + .5f);
            s.bias = .1f;
            P.s.push_back(s);
        }
        for (int e = -1; e <= 1; e += 2)
            for (int i = 0; i < 6; i++) {
                float u = i / 5.f;
                f3 p = V(e * (.17f + u * .20f), .285f + sinf(u * PI) * .035f, .625f - u * .09f);
                GStroke s = mk(p, V(0, 0, 1), V(e, .25f - u * .5f, 0), hair, .07f, .030f, B_FLAT, F_TWOSIDED, r.f());
                s.bias = .1f;
                P.s.push_back(s);
            }
        G.face = E.add(P);
    }
    {
        Part P;
        Sdf f = [](f3 p) {
            float d = std::max(sdEll(p - V(0, .03f, -.05f), V(.80f, .79f, .76f)), -(p.z - .16f + .55f * (p.y - .20f)) * -1.f);
            float bang = std::max(sdEll(p - V(0, .06f, 0), V(.77f, .75f, .74f)), -(p.y - .27f - .05f * sinf(p.x * 14)));
            return std::min(d, bang);
        };
        solid(
            P, f, V(-1), V(1), .06f,
            [=](f3 p, f3 n) { return cmix(hair, hex(0x8A5140), .5f * sat(n.y) * (noise(p * V(14, 3, 14)) > .5f)); }, hD, 7000, .26f, .05f,
            [](f3 p, f3) { return V(p.x * .3f, -1, 0); }, {B_STREAK, B_FUR}, 0, 611, .07f, .1f, .05f, .15f);
        G.hair = E.add(P);
    }
    {
        Part P;
        Sdf f = [](f3 p) {
            float d = std::max(sdEll(p - V(0, .22f, -.06f), V(.84f, .82f, .82f)), -(p.y - .34f));
            f3 q = p - V(0, .36f, -.05f);
            d = std::min(d, simd_length(f2{simd_length(f2{q.x, q.z}) - .78f, q.y}) - .125f);
            return std::min(d, simd_length(p - V(0, 1.18f, -.08f)) - .24f);
        };
        solid(
            P, f, V(-1.1f, .1f, -1.1f), V(1.1f, 1.6f, 1.1f), .06f,
            [=](f3 p, f3) { return p.y > .98f   ? fur
                                   : p.y < .50f ? cmix(red, fur, sinf(atan2f(p.z, p.x) * 16) > .3f)
                                                : red; }, rD, 8000,
            .15f, .05f, [](f3 p, f3) { return V(0, -1, 0); }, {B_CHUNK, B_FUR}, F_FUR, 621, .06f, .08f, .12f, .4f);
        G.hat = E.add(P);
    }
    {
        Part P;
        Sdf f = [](f3 p) {
            float y = sat((p.y + 2.6f) / 2.6f);
            float r = mixf(1.28f, .52f, powf(y, .8f));
            float d = std::max((simd_length(f2{p.x, p.z * 1.08f}) - r) * .8f, fabsf(p.y + 1.3f) - 1.3f) - .06f;
            f3 q = p - V(0, .06f, 0);
            return std::min(d, simd_length(f2{simd_length(f2{q.x, q.z}) - .46f, q.y}) - .17f);
        };
        solid(
            P, f, V(-1.6f, -2.9f, -1.6f), V(1.6f, .4f, 1.6f), .10f,
            [=](f3 p, f3) {
                if (p.y > -.14f || p.y < -2.42f) return fur;
                if (p.z > 0 && fabsf(p.x) < .06f) return cD;
                return cmix(coat, hex(0x57A08A), .35f * noise(p * 2.3f));
            },
            cD, 12000, .32f, .10f, [](f3 p, f3) { return V(p.x * .3f, -1, 0); }, {B_FLAT, B_STREAK, B_CHUNK}, 0, 631, .06f, .12f);
        G.coat = E.add(P);
    }
    {
        Part P;
        Sdf f = [](f3 p) {
            return sdCap(p, V(0), V(0, 0, 1), .25f, .23f);
        };
        solid(
            P, f, V(-.4f, -.4f, -.4f), V(.4f, .4f, 1.4f), .07f, [=](f3 p, f3) { return coat; }, cD, 2500, .28f, .09f,
            [](f3, f3) { return V(0, -.2f, 1); }, {B_FLAT, B_STREAK}, 0, 641);
        G.arm = E.add(P);
    }
    {
        Part P;
        Sdf f = [](f3 p) {
            float d = sdEll(p - V(0, 0, .16f), V(.17f, .13f, .24f));
            d = smin(d, sdCap(p, V(.10f, .02f, .06f), V(.24f, .05f, .20f), .07f, .06f), .06f);
            return std::min(d, sdCap(p, V(0, 0, -.12f), V(0, 0, -.06f), .22f, .22f));
        };
        solid(
            P, f, V(-.4f, -.4f, -.5f), V(.5f, .4f, .6f), .04f, [=](f3 p, f3) { return p.z < .02f ? fur : red; }, rD, 2500, .12f, .045f,
            [](f3, f3) { return V(0, 0, 1); }, {B_CHUNK, B_FUR}, F_FUR, 651, .05f, .08f, .1f);
        G.hand = E.add(P);
    }
    {
        Part P;
        Sdf f = [](f3 p) {
            return smin(sdCap(p, V(0, .7f, 0), V(0, .15f, 0), .26f, .24f), sdEll(p - V(0, .10f, .16f), V(.25f, .18f, .40f)), .1f);
        };
        solid(
            P, f, V(-.5f, -.3f, -.5f), V(.5f, 1.2f, .8f), .07f, [=](f3 p, f3) { return p.y > .66f ? fur : hex(0x8A4B2C); }, hex(0x3A1C20),
            2500, .18f, .06f, [](f3, f3) { return V(0, -1, .3f); }, {B_FLAT}, 0, 661);
        G.boot = E.add(P);
    }
    {
        Part P;
        Sdf f = [](f3 p) {
            float d = 1e9f;
            for (int i = 0; i < 6; i++) d = smin(d, sdEll(p - V(.03f * (i & 1 ? 1 : -1), -.16f * i, 0), V(.125f, .12f, .12f)), .03f);
            return std::min(d, sdEll(p - V(0, -1.05f, 0), V(.10f, .16f, .10f)));
        };
        solid(
            P, f, V(-.3f, -1.4f, -.3f), V(.3f, .3f, .3f), .04f, [=](f3 p, f3) { return p.y < -.86f && p.y > -.95f ? red : hair; }, hD, 2500,
            .16f, .035f, [](f3 p, f3) { return V(sinf(p.y * 20) * .6f, -1, 0); }, {B_STREAK, B_FUR}, 0, 671, .1f);
        G.braid = E.add(P);
    }
    {
        Part P;
        Sdf f = [](f3 p) {
            return sdEll(p, V(.5f, .36f, .5f));
        };
        solid(
            P, f, V(-.8f), V(.8f), .09f,
            [=](f3 p, f3) { return fabsf(sinf(atan2f(p.y, p.x) * 2.f + p.z * 5)) > .93f ? cmix(red, fur, .6f) : red; }, rD, 900, .34f,
            .075f, [](f3, f3) { return V(0, 0, 1); }, {B_CHUNK, B_FUR, B_STREAK}, F_FUR, 681, .06f, .08f, .08f, .25f);
        G.scarf = E.add(P);
    }
    G.eye = E.add(eyePart(.8f));
    G.eyeL = E.add(eyePart(.2f));
    return G;
}

// 围巾：沿折线放置重叠的小段
static void emitScarf(Frame& F, int part, const std::vector<f3>& pts, float r, float flat = .75f) {
    for (size_t i = 0; i + 1 < pts.size(); i++) {
        f3 a = pts[i], b = pts[i + 1], d = b - a;
        float l = simd_length(d);
        if (l < 1e-4f) continue;
        F.add(part, mLook((a + b) * .5f, d, V(.1f, 1, .05f)) * mS(V(r * 2, r * 2 * flat, l * 1.7f)));
    }
}

struct GirlPose {
    f3 pos = V(0);
    float yaw = 0, lean = 0, s = 1;
    float hy = 0, hp = 0, hr = 0, blink = 0, mood = .7f, lx = 0, ly = 0;
    f3 handL = V(.9f, 1.4f, 1.0f), handR = V(-.9f, 1.4f, 1.0f);
    float kneel = 0;
    float walk = 0, walkAmp = 0;
    bool scarf = true;
};

static void emitGirl(Frame& F, const GirlModel& G, const GirlPose& P) {
    float hipY = mixf(3.35f, 2.35f, P.kneel);
    m4 root = mT(P.pos) * mRy(P.yaw) * mS(P.s);
    float bob = fabsf(sinf(P.walk)) * .10f * P.walkAmp;
    m4 up = root * mT(V(0, hipY + bob, 0)) * mRx(P.lean) * mRz(sinf(P.walk) * .05f * P.walkAmp); // up 的原点在领口
    m4 cm = up * mS(V(1, mixf(1, .86f, P.kneel), 1));
    F.add(G.coat, cm);
    m4 hm = up * mT(V(0, .78f, .06f)) * mRy(P.hy) * mRx(P.hp) * mRz(P.hr);
    F.add(G.head, hm);
    F.add(G.face, hm, V(1), 1, {0, 0, 0, 0}, 0, false);
    F.add(G.hair, hm);
    F.add(G.hat, hm);
    for (int e = -1; e <= 1; e += 2) {
        f3 n = norm(V(e * .40f, .0f, .92f));
        Inst I;
        I.part = e > 0 ? G.eye : G.eyeL;
        I.M = hm * mLook(V(e * .275f, .02f, .625f), n, V(0, 1, 0)) * mS(V(.125f, .150f, .125f));
        I.shadow = false;
        I.tint = hex(0xF0B89E);
        I.prm = f4{P.blink, P.lx, P.ly, P.mood};
        F.dyn.push_back(I);
        F.add(G.braid, hm * mT(V(e * .62f, -.42f, .12f)) * mRz(e * .12f) * mRx(-P.hp * .8f));
    }
    for (int e = -1; e <= 1; e += 2) {
        f3 sh = mp(up, V(e * .56f, -.34f, .05f)), hd = mp(root, e > 0 ? P.handL : P.handR);
        f3 d = hd - sh;
        float L = simd_length(d), seg = 1.02f * P.s;
        float h = sqrtf(std::max(0.f, seg * seg - L * L * .25f));
        f3 bendDir = norm(mv(root, V(e * .7f, -.75f, -.1f)));
        bendDir = norm(bendDir - norm(d) * simd_dot(bendDir, norm(d)));
        f3 el = (sh + hd) * .5f + bendDir * h;
        F.add(G.arm, mLook(sh, el - sh, V(0, 1, .1f)) * mS(V(P.s, P.s, simd_length(el - sh))));
        F.add(G.arm, mLook(el, hd - el, V(0, 1, .1f)) * mS(V(P.s * .92f, P.s * .92f, simd_length(hd - el))));
        F.add(G.hand, mLook(hd, hd - el, V(0, 1, .1f)) * mS(V(P.s * (e > 0 ? -1.f : 1.f), P.s, P.s)));
    }
    if (P.kneel < .97f)
        for (int e = -1; e <= 1; e += 2) {
            float ph = P.walk + (e > 0 ? 0 : PI);
            F.add(G.boot, root * mT(V(e * .42f, std::max(0.f, sinf(ph)) * .35f * P.walkAmp, cosf(ph) * .5f * P.walkAmp)));
        }
    if (P.scarf) {
        std::vector<f3> q;
        for (int i = 0; i <= 16; i++) {
            float a = i / 16.f * 2 * PI;
            q.push_back(mp(up, V(sinf(a) * .56f, .10f + .05f * cosf(a), cosf(a) * .56f)));
        }
        emitScarf(F, G.scarf, q, .21f * P.s);
        std::vector<f3> t;
        for (int i = 0; i <= 8; i++) {
            float u = i / 8.f;
            t.push_back(
                mp(up, V(.26f + .05f * sinf(u * 5 + F.t * 2), .02f - u * 1.35f, .60f + .28f * u + .05f * sinf(F.t * 1.7f + u * 3))));
        }
        emitScarf(F, G.scarf, t, .20f * P.s, .4f);
    }
}
