// 分镜：每个函数搭一个景并给出随时间变化的表演。
#pragma once

// ---------- 通用小件 ----------
struct Props {
    int motes, petal, leafA, leafB, snow, rain, drop, wingA, wingB, bug, glowSun, spark, egg0, eggB, eggT, eggD, eggBT, eggBD, crack, nest;
    std::vector<int> leaves;
} PR;

static void needEggs(Engine& E) {
    f3 c = hex(0xF3E9D6), sp = hex(0xB9A48C), g = hex(0xE6E2DC), gs = hex(0xA9A2B4);
    c = hex(0xFFF0D2);
    sp = hex(0xD2AE84);
    PR.egg0 = E.add(egg(c, sp, 0, 701));
    PR.eggT = E.add(egg(c, sp, 1, 701));
    PR.eggD = E.add(egg(c, sp, 2, 701));
    PR.eggB = E.add(egg(g, gs, 0, 702));
    PR.eggBT = E.add(egg(g, gs, 1, 702));
    PR.eggBD = E.add(egg(g, gs, 2, 702));
    PR.crack = E.add(crackPart(703));
    PR.nest = E.add(nest(1.55f, 704));
}

static void needAir(Engine& E, int season) {
    PR.motes = E.add(oneStroke(B_GLOW, V(1.0f, .82f, .45f), 1, 1, F_GLOW));
    PR.spark = E.add(oneStroke(B_SPARK, V(1, .95f, .8f), 1, 1, F_GLOW));
    PR.petal = E.add(oneStroke(B_PETAL, hex(0xFFC4D6), 1, .62f, F_LEAF, .4f, .18f));
    for (f3 c : {hex(0xE07B28), hex(0xF5A832), hex(0xC8402A), hex(0xFFD060)})
        PR.leaves.push_back(E.add(oneStroke(B_LEAF, c, 1, .52f, F_LEAF, .3f, .15f)));
    PR.snow = E.add(oneStroke(B_BLOB, V(.96f, .97f, 1.05f), 1, .92f, F_NOSHADOW));
    PR.rain = E.add(oneStroke(B_LINE, V(.72f, .82f, .90f), 1, .022f, F_NOLIGHT));
    PR.drop = E.add(oneStroke(B_DAB, V(.85f, .93f, 1.05f), 1, .7f, F_NOLIGHT));
    (void)season;
}

static void needBug(Engine& E, f3 c, f3 d) {
    for (int k = 0; k < 2; k++) {
        Part P;
        P.proxy = P.under = false;
        Rng r(5 + k);
        auto put = [&](f3 p, f3 t, f3 col, float l, float w, int b, float bias) {
            GStroke s = mk(p + t * l * .5f, V(0, 1, 0), t, col, l, w, b, F_LEAF | F_TWOSIDED | F_DECAL, r.f());
            s.bias = bias;
            P.s.push_back(s);
        };
        if (k == 0) {
            put(V(.02f, 0, .02f), norm(V(1, 0, .75f)), c, 1.0f, .72f, B_PETAL, 0);
            put(V(.02f, 0, -.02f), norm(V(.9f, 0, -.6f)), cmix(c, d, .4f), .72f, .58f, B_PETAL, 0);
            put(V(.55f, .01f, .42f), norm(V(1, 0, .75f)), d, .42f, .30f, B_DAB, .02f);
            put(V(.2f, .01f, .12f), norm(V(1, 0, .75f)), V(1, 1, .9f), .35f, .08f, B_FLAT, .03f);
        } else {
            put(V(0, .02f, .42f), V(0, 0, -1), hex(0x2A1C24), .9f, .14f, B_LEAF, .02f);
            put(V(0, .04f, .40f), norm(V(.3f, .3f, 1)), hex(0x2A1C24), .4f, .02f, B_LINE, .02f);
            put(V(0, .04f, .40f), norm(V(-.3f, .3f, 1)), hex(0x2A1C24), .4f, .02f, B_LINE, .02f);
        }
        (k ? PR.wingB : PR.wingA) = E.add(P);
    }
}

static void butterfly(Frame& F, f3 p, float yaw, float s, float t) {
    float a = .25f + .85f * fabsf(sinf(t * 11));
    m4 r = mT(p + V(0, .06f * sinf(t * 11), 0)) * mRy(yaw) * mRx(-.35f) * mS(s);
    F.add(PR.wingB, r);
    F.add(PR.wingA, r * mRz(a));
    F.add(PR.wingA, r * mS(V(-1, 1, 1)) * mRz(a));
}

static float wrapf(float x, float lo, float hi) {
    float w = hi - lo;
    x = fmodf(x - lo, w);
    return lo + (x < 0 ? x + w : x);
}

// 在镜头周围的盒子里循环飘落的小东西
static void drift(Frame& F, const std::vector<int>& parts, int n, float t, f3 c, f3 half, f3 vel, float sway, float s0, float s1,
                  float spin, uint64_t seed, float alpha = 1) {
    Rng r(seed);
    for (int i = 0; i < n; i++) {
        f3 b = V(r.r(-1, 1), r.r(-1, 1), r.r(-1, 1)) * half;
        float ph = r.f() * 6.28f, sp = r.r(.7f, 1.3f), s = r.r(s0, s1), ax = r.f() * 6.28f;
        f3 p = b + vel * (t * sp) + V(sinf(t * 1.1f + ph), .3f * sinf(t * 1.7f + ph * 2), cosf(t * .9f + ph)) * sway;
        for (int k = 0; k < 3; k++) p[k] = wrapf(p[k], -half[k], half[k]);
        float edge = sat((half.y - fabsf(p.y)) / (half.y * .12f));
        F.add(parts[i % parts.size()], mT(c + p) * mRy(ax + t * spin * sp) * mRx(ph + t * spin * .8f) * mS(s), V(1), alpha * edge,
              {0, 0, 0, 0}, 0, false);
    }
}

static void face(Frame& F, int part, f3 p, float s, f3 tint = V(1), float a = 1) {
    f3 z = norm(F.eye - p);
    F.add(part, mLook(p, z, V(0, 1, 0)) * mS(s), tint, a, {0, 0, 0, 0}, 0, false);
}

static void motes(Frame& F, int n, float t, f3 c, f3 half, float s, f3 tint, uint64_t seed) {
    Rng r(seed);
    for (int i = 0; i < n; i++) {
        f3 b = V(r.r(-1, 1), r.r(-1, 1), r.r(-1, 1)) * half;
        float ph = r.f() * 6.28f;
        f3 p = c + b + V(sinf(t * .5f + ph), sinf(t * .37f + ph * 2) * .6f, cosf(t * .43f + ph)) * .5f;
        float tw = .35f + .65f * powf(.5f + .5f * sinf(t * 2.1f + ph * 3), 2);
        face(F, PR.motes, p, s * r.r(.6f, 1.6f), tint * tw);
    }
}

static void wake(Frame& F, const std::function<f2(float)>& path, float t, float amp = .16f, int n = 4, float every = .55f,
                 float speed = .75f) {
    float k0 = floorf(t / every);
    for (int i = 0; i < n; i++) {
        float tk = (k0 - i) * every, age = t - tk;
        f2 p = path(tk);
        F.rings.push_back({p.x, p.y, .12f + age * speed, amp * expf(-age * 1.0f) * sat(age * 5)});
    }
}

struct KF {
    float t, v;
};

static float key(float t, std::initializer_list<KF> k) {
    const KF* a = k.begin();
    if (t <= a->t) return a->v;
    for (; a + 1 != k.end(); a++)
        if (t < a[1].t) return mixf(a->v, a[1].v, sstep(a->t, a[1].t, t));
    return a->v;
}

static float talk(float t, float a, float b) {
    if (t < a || t > b) return 0;
    return pulse(a, a + .08f, b - .1f, b, t) * (.35f + .65f * fabsf(sinf((t - a) * 9.5f + sinf(t * 5))));
}

static f3 hand(float t, float a) {
    return V(wob(t, .7f, 1), wob(t, .9f, 4) * .7f, wob(t, .6f, 7) * .5f) * a;
}

static void eggAt(Frame& F, f3 p, float s, bool big, float wobA, float crackA, float open, float t, float ph, bool noTop = false) {
    m4 b = mT(p) * mRy(ph) * mRz(sinf(t * 17 + ph) * wobA) * mRx(cosf(t * 13 + ph) * wobA * .7f + .10f) * mS(s) * mT(V(0, .45f, 0));
    if (open <= 0) {
        F.add(big ? PR.eggB : PR.egg0, b);
        if (crackA > 0) F.add(PR.crack, b, V(1), crackA, {0, 0, 0, 0}, 0, false);
        return;
    }
    F.add(big ? PR.eggBD : PR.eggD, b);
    if (noTop) return;
    float a = open;
    f3 off = V(.55f * a, .75f * sinf(std::min(a, 1.f) * PI * .80f) - .38f * a * a, -.35f * a);
    F.add(big ? PR.eggBT : PR.eggT, b * mT(off) * mRz(-1.9f * a) * mRx(-.5f * a));
}

static DuckPose hatch(f3 p, float yaw, float up, float s) {
    DuckPose d;
    d.pos = p + V(0, mixf(-.62f, -.05f, up) * s, 0);
    d.yaw = yaw;
    d.sit = true;
    d.s = s;
    d.squash = .10f * (1 - up);
    d.legs = false;
    return d;
}

static float nestClear(float x, float z) {
    return simd_length(f2{x, z - 15.6f}) < 2.05f ? 0.f : .9f;
}

static void summerPond(Stage& S, const Light& L, int trees = 44, int gr = 2600) {
    S.sky(L);
    S.ground(pondH);
    S.makeTrees();
    S.ridges();
    S.treeLine(pondH, trees, 3, 26, [&](float x, float z) { return z < 6 && !(z > -4 && fabsf(x) < 20); });
    S.grassField(pondH, nestClear, gr, 34, .5f, 1.6f);
}

// ---------- 夏 ----------
static std::vector<int> titleParts(Engine& E, const char* dir) {
    std::vector<int> r;
    FILE* f = fopen((std::string(dir) + "/title.bin").c_str(), "rb");
    static float D[3][120][120];
    if (f) {
        fread(D, 4, 3 * 120 * 120, f);
        fclose(f);
    }
    for (int k = 0; k < 6; k++) {
        auto* d = &D[k % 3];
        bool bk = k > 2;
        bool ya = k % 3 == 2;
        float gr = bk ? (ya ? .036f : .045f) : (ya ? .010f : .020f);
        Sdf s = [=](f3 p) {
            float x = (p.x + .5f) * 119, y = (.5f - p.y) * 119;
            x = std::clamp(x, 0.f, 118.f);
            y = std::clamp(y, 0.f, 118.f);
            int i = int(x), j = int(y);
            float u = x - i, v = y - j;
            float a = mixf(mixf((*d)[j][i], (*d)[j][i + 1], u), mixf((*d)[j + 1][i], (*d)[j + 1][i + 1], u), v) - gr;
            f2 q = {a + .018f, fabsf(p.z) - .055f + .018f};
            return std::min(std::max(q.x, q.y), 0.f) + simd_length(simd_max(q, f2{0, 0})) - .018f;
        };
        Part P;
        solid(
            P, s, V(-.52f, -.52f, -.11f), V(.52f, .52f, .11f), .0095f,
            [=](f3 p, f3 n) {
                return cmix(hex(0xFFF6DC), hex(0xFFC23A), sstep(.20f, -.42f, p.y) * .95f) * (bk ? V(0) : V(1)) +
                       (bk ? hex(0x1F5A6A) : V(0));
            },
            bk ? hex(0x123A50) : hex(0xE08A3A), bk ? 20000 : (ya ? 32000 : 26000), ya ? .028f : .038f, ya ? .012f : .016f,
            [](f3 p, f3 n) { return V(noise(p * 9) - .5f, -.4f, .1f); }, {B_FLAT, B_CHUNK, B_STREAK}, F_GLOSS, 801 + k, .035f, .08f, .02f,
            .9f);
        r.push_back(E.add(P));
    }
    return r;
}

static std::string gDir;

static void s01(Film& M) { // 白纸上，池塘被一笔笔画出来；片名浮在水面上
    Engine& E = M.E;
    Stage S(E, SUMMER, f2{0, 17});
    Light L = lSummer();
    summerPond(S, L, 46);
    S.treeAt(pondH, -17.5f, 1, 1.25f, 10);
    S.treeAt(pondH, 19, -4, 1.15f, 1);
    needAir(E, 0);
    needBug(E, hex(0xFF9E4A), hex(0x7A2E2A));
    auto T = titleParts(E, gDir.c_str());
    S.reedRing(46, [](float x, float z) { return z < 8 || fabsf(x) > 6; });
    for (auto p : {f2{-5.6f, 13.4f}, f2{-6.6f, 13.9f}, f2{6.4f, 13.6f}, f2{7.4f, 13.2f}, f2{-4.9f, 14.6f}}) S.reed(p.x, p.y, 1.05f);
    S.flowerField(pondH, 700, 16, [](float, float) { return 1; });
    S.lilies(66, [](float x, float z) { return z > -9; });
    S.water(V(1, 0, 0));
    M.anim = [=](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .05f;
        F.eye = V(.5f - t * .06f, 2.75f - t * .02f, 19.4f - t * .20f);
        F.look = V(-.2f, 1.75f, 0);
        F.fov = 40;
        F.paint = t < 6.4f ? .02f + t / 3.7f : 9;
        F.paintC = {0, 6};
        F.paintR = 26;
        if (F.paint > 1.72f) F.paint = 9;
        for (int k = 0; k < 3; k++) {
            float a = ease(5.0f + k * .35f, 6.1f + k * .35f, t), o = ease(10.2f + k * .15f, 12.0f + k * .15f, t);
            if (a <= 0 || o >= 1) continue;
            float s = 2.9f * (.6f + .4f * backOut(5.0f + k * .35f, 6.2f + k * .35f, t));
            F.add(T[k],
                  mT(V((k - 1) * 3.15f, 1.98f + .06f * sinf(t * 1.3f + k), 7.6f)) * mRy(-.10f * (k - 1) + .03f * sinf(t * .8f + k)) * mS(s),
                  V(1), a, f4{o, 0, 0, 0});
            F.add(T[k + 3],
                  mT(V((k - 1) * 3.15f, 1.98f + .06f * sinf(t * 1.3f + k), 7.6f)) * mRy(-.10f * (k - 1) + .03f * sinf(t * .8f + k)) *
                      mT(V(0, 0, -.16f * s)) * mS(V(s, s, s * .5f)),
                  V(1), a, f4{o, 0, 0, 0}, 0, false);
        }
        if (t > 5) motes(F, 60, t, V(0, 2, 10), V(9, 2.2f, 6), .09f, V(.9f, .75f, .4f) * ease(5, 8, t), 3);
        butterfly(F, V(-3 + (t - 7) * .7f, 2.1f + .35f * sinf(t * 1.6f), 12.5f), 1.2f, .22f, t);
    };
}

static const f3 NP = V(0, 0, 15.6f); // 巢的位置

static void nestSet(Film& M, Stage& S, const Light& L, bool sky = true) {
    Engine& E = M.E;
    if (sky)
        summerPond(S, L, 40, 3000);
    else {
        S.ground(pondH);
        S.makeTrees();
        S.ridges();
        S.treeLine(pondH, 40, 3, 26, [&](float x, float z) { return z < 6 && !(z > -4 && fabsf(x) < 20); });
        S.grassField(pondH, nestClear, 3000, 34, .5f, 1.9f);
    }
    needEggs(E);
    needAir(E, 0);
    float y = pondH(NP.x, NP.z);
    E.place(PR.nest, mT(V(NP.x, y - .02f, NP.z)));
    for (auto p : {f2{-2.5f, 14.5f}, f2{-3.3f, 14.9f}, f2{-2.9f, 13.9f}, f2{2.6f, 14.2f}, f2{3.4f, 14.6f}, f2{3.0f, 13.6f},
                   f2{-4.2f, 14.4f}, f2{4.4f, 14.0f}, f2{-5.2f, 13.6f}, f2{5.6f, 13.4f}})
        S.reed(p.x, p.y, S.r.r(.8f, 1.05f));
    S.reedRing(26, [](float x, float z) { return z < 4; });
    S.flowerField(pondH, 420, 9, [](float x, float z) { return simd_length(f2{x, z - 15.6f}) > 2.6f ? 1.f : 0.f; });
    S.lilies(46, [](float x, float z) { return z > -9; });
    S.water(V(1, 0, 0));
}

static const f3 EGG[5] = {V(-.72f, 0, .30f), V(-.18f, 0, .74f), V(.52f, 0, .62f), V(-.62f, 0, -.42f), V(.30f, 0, -.18f)};

static void s02(Film& M) {
    Stage S(M.E, SUMMER, f2{0, 18});
    Light L = lSummer();
    nestSet(M, S, L);
    M.needMom();
    needBug(M.E, hex(0xFFE27A), hex(0xD98A2E));
    float y = pondH(NP.x, NP.z);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.eye = V(2.6f - t * .16f, y + 1.9f - t * .03f, 21.6f - t * .13f) + hand(t, .02f);
        F.look = V(-.15f, y + 1.25f, 15.4f);
        F.fov = 33;
        for (int i = 0; i < 5; i++)
            if (i != 4) eggAt(F, V(NP.x, y + .12f, NP.z) + EGG[i] * 1.25f, .82f, false, 0, 0, 0, t, i * 1.3f);
        DuckPose p;
        p.pos = V(-.05f, y + .30f, 15.5f);
        p.yaw = .85f;
        p.sit = true;
        p.breath = sinf(t * 2.0f);
        p.hy = key(t, {{0, -.15f}, {2.2f, -.15f}, {3.2f, -.55f}, {5.0f, -.55f}, {6.2f, -.1f}});
        p.hp = key(t, {{0, .0f}, {2.2f, 0}, {3.2f, .42f}, {5.0f, .42f}, {6.2f, .02f}});
        p.hOff = V(0, .02f * sinf(t * 2.0f), .0f) + V(0, -.12f, .06f) * pulse(2.2f, 3.2f, 5, 6.2f, t);
        p.mood = .55f;
        p.blink = std::max(blinkAt(t, .3f), .35f * pulse(2.4f, 3.4f, 4.8f, 5.8f, t));
        p.wl = p.wr = .04f + .02f * sinf(t * 2.0f);
        emitDuck(F, M.C.mom, p);
        motes(F, 45, t, V(0, 2, 15), V(5, 1.8f, 5), .05f, V(.9f, .75f, .4f), 5);
        butterfly(F, V(3.0f - t * .22f, y + 1.7f + .3f * sinf(t * 2), 16.9f), -1.3f, .15f, t);
    };
}

static void s03(Film& M) {
    Stage S(M.E, SUMMER, f2{0, 18});
    Light L = lSummer();
    nestSet(M, S, L);
    M.needMom();
    M.needKids(4);
    float y = pondH(NP.x, NP.z) + .12f;
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.eye = V(-1.3f + t * .10f, y + 2.15f - t * .05f, 21.6f - t * .07f) + hand(t, .015f);
        F.look = V(-.25f, y + .98f, 15.6f);
        F.fov = 32;
        const float T0[4] = {2.6f, 3.7f, 4.7f, 5.5f};
        for (int i = 0; i < 4; i++) {
            int e = i < 2 ? i : i == 2 ? 2 : 3;
            f3 p = V(NP.x, y, NP.z) + EGG[e] * 1.18f;
            float h = T0[i], op = easeOut(h, h + .55f, t), up = backOut(h + .05f, h + .85f, t);
            float wb = .06f * pulse(h - 2.4f, h - 2.1f, h - .1f, h, t) * (sinf(t * 5 + i) > -.2f);
            eggAt(F, p, .92f, false, wb, ease(h - 1.5f - (i == 0), h - 1.3f - (i == 0), t), op, t, i * 1.4f);
            if (t > h) {
                DuckPose d = hatch(p + V(0, .16f, 0), -.25f + .35f * (i - 1.5f), up, .80f);
                d.hy = .3f * wob(t, 1.5f, i * 2);
                d.hr = .14f * wob(t, 1.9f, i * 3);
                d.beak = std::max(talk(t, 7.2f + i * .05f, 9.0f), pulse(h + .4f, h + .55f, h + .9f, h + 1.1f, t));
                d.blink = std::max(blinkAt(t, i * .37f, 2.2f), 1 - ease(h + .1f, h + .6f, t));
                d.mood = .75f;
                d.wl = d.wr = .55f * std::max(0.f, sinf(t * 12 + i)) * pulse(7.0f, 7.3f, 8.9f, 9.3f, t);
                d.hOff = V(0, .03f * sinf(t * 9 + i) * (t > 7.1f), 0);
                emitDuck(F, M.C.kids[i], d);
            }
        }
        eggAt(F, V(NP.x, y, NP.z) + EGG[4] * 1.1f + V(.02f, 0, -.28f), 1.22f, true, 0, 0, 0, t, 2);
        DuckPose p;
        p.pos = V(-2.15f, y - .1f, 14.4f);
        p.yaw = 1.0f;
        p.mood = .7f;
        p.hp = .42f;
        p.hy = .15f + .10f * sinf(t * .9f);
        p.hOff = V(0, -.05f, .16f);
        p.blink = blinkAt(t, .6f);
        emitDuck(F, M.C.mom, p);
        motes(F, 40, t, V(0, 2, 15.5f), V(4, 1.6f, 4), .045f, V(.9f, .75f, .4f), 6);
    };
}

static void s04(Film& M) {
    Stage S(M.E, SUMMER, f2{0, 18});
    Light L = lSummer();
    nestSet(M, S, L);
    M.needMom();
    M.needKids(4);
    float y = pondH(NP.x, NP.z) + .12f;
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.eye = V(1.35f - t * .07f, y + 1.65f, 20.9f - t * .10f) + hand(t, .012f);
        F.look = V(-.10f, y + 1.16f, 15.4f);
        F.fov = 32;
        f3 ep = V(0, y, 15.75f);
        eggAt(F, ep, 1.30f, true, .012f * pulse(5.8f, 6, 6.6f, 6.9f, t), 0, 0, t, 2);
        f3 kp[4] = {V(-1.35f, y + .28f, 16.15f), V(1.30f, y + .28f, 16.05f), V(.95f, y + .3f, 16.75f), V(-.85f, y + .3f, 16.85f)};
        float ky[4] = {1.35f, -1.35f, -2.35f, 2.5f};
        for (int i = 0; i < 2; i++) {
            DuckPose d;
            d.pos = kp[i];
            d.yaw = ky[i] + .2f;
            d.sit = true;
            d.s = .92f;
            d.hy = (i ? .25f : -.35f) * pulse(1, 1.6f, 3, 3.6f, t);
            d.hr = (i ? -.32f : .28f) * ease(.8f + i * .5f, 1.6f + i * .5f, t);
            d.hp = .10f;
            d.blink = blinkAt(t, i * .41f, 2.5f);
            d.mood = .3f;
            emitDuck(F, M.C.kids[i], d);
        }
        DuckPose p;
        p.pos = V(-1.35f, y - .1f, 13.9f);
        p.yaw = .62f;
        p.mood = .75f;
        float dn = ease(2.6f, 4.0f, t);
        p.hp = .15f + .38f * dn;
        p.hy = -.05f;
        p.hOff = V(0, -.20f, .30f) * dn;
        p.beak = talk(t, 5.4f, 8.1f) * .55f;
        p.blink = std::max(blinkAt(t, .6f), .4f * dn * (t < 4.5f));
        emitDuck(F, M.C.mom, p);
        motes(F, 40, t, V(0, 2, 15.5f), V(4, 1.6f, 4), .045f, V(.9f, .75f, .4f), 7);
    };
}

static void s05(Film& M) {
    Engine& E = M.E;
    Stage S(E, SUMMER, f2{0, 18});
    Light A = lSummer(), B = lSunset(), N = lNight(), D = lSummer(V(.45f, .30f, -.80f));
    D.sunCol = V(1.55f, 1.05f, .62f);
    B.sunDir = V(-.75f, .12f, -.6f);
    nestSet(M, S, A, false);
    M.needGrey();
    M.needMom();
    int sk[4];
    {
        int i = 0;
        for (auto* l : {&A, &B, &N, &D}) {
            l->sky.seed = 1;
            l->sky.n = 9000;
            sk[i++] = E.add(skyDome(l->sky));
        }
    }
    int moon = E.add(disc(V(.20f, .34f, -.90f), 400, 26, hex(0xFFF7DC), hex(0xE8D8A8), V(.30f, .34f, .42f), 3.2f, 9));
    float y = pondH(NP.x, NP.z) + .12f;
    M.anim = [=, &M](float t, Frame& F) {
        float a = ease(.1f, 1.0f, t), b = ease(1.0f, 1.9f, t), c = ease(2.3f, 3.5f, t);
        Light L = mixL(mixL(mixL(A, B, a), N, b), D, c);
        apply(F, L);
        F.water = true;
        float al[4] = {1, a, b, c};
        for (int i = 0; i < 4; i++)
            if (al[i] > 0 && (i == 3 || al[i + 1] < 1))
                F.add(sk[i], mRy(t * .02f) * mS(1 - .012f * i), V(1), al[i], {0, 0, 0, 0}, 0, false);
        if (b > 0 && c < 1) F.add(moon, mT(V(0, -40 + 60 * ease(1.2f, 3.2f, t), 0)), V(1), b * (1 - c), {0, 0, 0, 0}, 0, false);
        F.eye = V(.55f - t * .03f, y + 1.45f, 20.9f - t * .11f) + hand(t, .010f);
        F.look = V(-.22f, y + 1.12f, 15.6f);
        F.fov = 32;
        f3 ep = V(0, y, 15.75f);
        float h = 5.0f;
        eggAt(F, ep, 1.30f, true, .07f * pulse(3.3f, 3.5f, h - .1f, h, t), ease(3.3f, 3.5f, t), t > h ? 1e-4f : 0, t, 2, t > h);
        if (t > h) {
            float up = backOut(h + .1f, h + 1.1f, t);
            DuckPose d = hatch(ep + V(0, .26f, 0), .0f, backOut(h + .1f, h + 1.1f, t), .80f);
            d.blink = 1 - ease(h + .8f, h + 1.4f, t) + blinkAt(t, .9f) * (t > 7);
            d.mood = .3f;
            d.hr = .12f * sinf(t * 2.4f);
            d.hy = .2f * sinf(t * 1.3f);
            f3 hc = emitDuck(F, M.C.grey, d);
            f3 top = mixv(ep + V(0, .585f, 0), hc + V(0, .13f, -.02f), ease(h, h + .5f, t));
            F.add(PR.eggBT, mT(top) * mRy(d.yaw + d.hy) * mRz(d.hr + .22f * up + .05f * sinf(t * 6) * (1 - ease(h + 1, h + 2.2f, t))) *
                                mRx(-.18f * up) * mS(mixf(1.30f, 1.0f, up)) * mT(V(0, -.06f * up, 0)));
        }
        DuckPose p;
        p.pos = V(-1.75f, y + .0f, 14.2f);
        p.yaw = .72f;
        p.sit = true;
        p.mood = .6f;
        float sl = b * (1 - c);
        p.blink = std::max(sl, blinkAt(t, .6f));
        p.hp = .25f + .35f * sl;
        p.hOff = V(0, -.18f * sl, .08f);
        emitDuck(F, M.C.mom, p);
        if (sl > .2f)
            motes(F, 26, t, V(0, 1.4f, 14), V(5, 1.2f, 4), .10f, V(.8f, 1.0f, .35f) * sl, 8);
        else
            motes(F, 40, t, V(0, 2, 15.5f), V(4, 1.6f, 4), .045f, V(.9f, .75f, .4f), 7);
    };
}

static void s06(Film& M) {
    Stage S(M.E, SUMMER, f2{0, 18});
    Light L = lSummer(V(.55f, .42f, -.60f));
    S.lanes = {{f2{0, 17.4f}, f2{-.7f, 21.2f}, 1.7f, 1.3f}};
    nestSet(M, S, L);
    M.needGrey();
    float y = pondH(0, 17.2f);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.eye = V(-.75f + t * .10f, y + 1.55f, 23.0f - t * .10f) + hand(t, .010f);
        F.look = V(.02f, y + .94f, 17.4f);
        F.fov = 28;
        DuckPose d;
        d.pos = V(0, y, 17.4f);
        d.yaw = -.18f + .12f * sinf(t * .8f);
        d.breath = sinf(t * 2.4f);
        d.hy = key(t, {{0, 0}, {1.4f, .45f}, {2.4f, .45f}, {3.2f, -.35f}, {4.4f, -.35f}, {5.2f, 0}, {6.2f, .40f}, {8.6f, .40f}});
        d.hr = key(t, {{0, 0}, {5.8f, 0}, {6.4f, .22f}, {8.0f, .22f}, {8.6f, .0f}});
        d.hp = .02f;
        d.lx = d.hy * .8f * (1 - ease(5.2f, 6.2f, t));
        d.wl = d.wr = .45f * fabsf(sinf(t * 10)) * pulse(.5f, .7f, 1.2f, 1.4f, t);
        d.squash = .08f * pulse(6.5f, 6.8f, 6.9f, 7.2f, t) - .05f * pulse(7.0f, 7.2f, 7.7f, 8.0f, t);
        d.beak = pulse(6.95f, 7.15f, 7.65f, 7.9f, t);
        d.hOff = V(0, .05f, .03f) * pulse(6.95f, 7.2f, 7.7f, 8.0f, t);
        d.blink = blinkAt(t, .2f, 2.6f);
        d.mood = .35f;
        emitDuck(F, M.C.grey, d);
        motes(F, 50, t, V(0, y + 1, 17), V(4, 1.5f, 4), .040f, V(.9f, .75f, .4f), 9);
    };
}

static void s07(Film& M) {
    Stage S(M.E, SUMMER, f2{0, 18});
    Light L = lSummer(V(-.45f, .45f, .62f));
    S.lanes = {{f2{0, 17.f}, f2{.3f, 21.8f}, 3.0f, 1.6f}};
    nestSet(M, S, L);
    M.needKids(4);
    M.needGrey();
    float y = pondH(0, 17.2f);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.rim = .5f;
        F.water = true;
        F.eye = V(.3f - t * .05f, y + 1.30f, 21.8f - t * .06f) + hand(t, .010f);
        F.look = V(0, y + .62f, 17.f);
        F.fov = 32;
        for (int i = 0; i < 4; i++) {
            float s0 = .3f + i * .32f;
            DuckPose d;
            d.pos = V((i - 1.5f) * 1.08f, y, 17.1f + .16f * (i % 2));
            d.yaw = -.10f * (i - 1.5f);
            float tl = backOut(s0, s0 + .5f, t) * (t > s0);
            d.hr = (i % 2 ? -.42f : .42f) * tl;
            d.hp = -.02f;
            d.hOff = V((i % 2 ? .05f : -.05f) * tl, 0, .04f * tl);
            d.beak = talk(t, 3.05f + i * .06f, 4.95f) * (i == 1 || i == 2 ? 1.f : .5f);
            d.blink = blinkAt(t, i * .31f, 2.3f);
            d.lx = -.1f * (i - 1.5f);
            d.breath = sinf(t * 2.4f + i);
            d.mood = .1f;
            emitDuck(F, M.C.kids[i], d);
        }
        DuckPose g;
        g.pos = V(-1.75f, y, 20.0f);
        g.yaw = 2.75f;
        g.hOff = V(0, -.04f, 0);
        g.hp = .1f;
        emitDuck(F, M.C.grey, g);
    };
}

static void s08a(Film& M) {
    Stage S(M.E, SUMMER, f2{0, 18});
    Light L = lSummer();
    S.lanes = {{f2{0, 17.f}, f2{1.1f, 22.2f}, 2.3f, 1.4f}};
    nestSet(M, S, L);
    M.needMom();
    M.needGrey();
    float y = pondH(0, 17.2f);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.eye = V(1.1f - t * .06f, y + 1.45f, 23.2f - t * .10f) + hand(t, .010f);
        F.look = V(.12f, y + 1.34f, 17.1f);
        F.fov = 31;
        float a = ease(.3f, 1.5f, t);
        DuckPose p;
        p.pos = V(-.55f, y, 16.7f);
        p.yaw = .42f;
        p.hug = a;
        p.wl = .05f;
        p.hp = .42f * a;
        p.hy = .42f * a;
        p.hr = -.12f * a;
        p.hOff = V(.14f, -.14f, .08f) * a;
        p.mood = .8f;
        p.blink = std::max(blinkAt(t, .4f), ease(1.8f, 2.4f, t) * .9f);
        emitDuck(F, M.C.mom, p);
        DuckPose d;
        d.pos = V(.72f - .10f * a, y, 17.55f);
        d.yaw = -.15f;
        d.hr = .20f * a;
        d.hy = -.35f * a;
        d.hp = -.18f * a;
        d.mood = .75f * a;
        d.lx = -.5f * a;
        d.ly = .5f * a;
        d.blink = std::max(blinkAt(t, .8f), ease(2.2f, 2.8f, t));
        emitDuck(F, M.C.grey, d);
        motes(F, 50, t, V(0, y + 1, 17), V(4, 1.5f, 4), .040f, V(.9f, .75f, .4f), 9);
    };
}

static void s08b(Film& M) {
    Stage S(M.E, SUMMER, f2{0, 9});
    Light L = lSummer();
    summerPond(S, L, 46);
    S.treeAt(pondH, -15, -13, 1.2f, 10);
    M.needMom();
    M.needGrey();
    M.needKids(4);
    needAir(M.E, 0);
    needBug(M.E, hex(0x8FC8F0), hex(0x2E5FA8));
    S.reedRing(40, [](float x, float z) { return z < 6; });
    S.lilies(46, [](float x, float z) { return z < 0 || z > 5.8f; });
    S.water(V(1, 0, 0));
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .045f;
        auto path = [](float u) {
            return f2{u, 2.6f + .5f * sinf(u * .55f)};
        };
        float x0 = -.6f + t * .95f;
        F.eye = V(x0 * .85f - .1f, 1.75f, 11.8f - t * .05f) + hand(t, .015f);
        F.look = V(x0 * .85f - .30f, 1.0f, 2.4f);
        F.fov = 36;
        for (int i = 0; i < 6; i++) {
            float off = i == 0 ? 0 : 1.05f + i * 1.12f + (i == 5 ? .35f : 0);
            float x = x0 + 1.8f - off, hop = i == 5 ? .10f * fabsf(sinf(t * 3)) * pulse(1.2f, 1.8f, 3.6f, 4.2f, t) : 0;
            f2 q = path(x);
            DuckPose d;
            d.pos = V(q.x, .02f * sinf(t * 2.6f + i * 1.3f) + hop, q.y);
            d.yaw = PI / 2 - .28f * cosf(x * .55f);
            d.swim = true;
            d.pitch = .05f * sinf(t * 2.6f + i * 1.3f + 1);
            d.roll = .04f * sinf(t * 1.9f + i);
            d.mood = .7f;
            d.blink = blinkAt(t, i * .27f, 2.8f);
            d.hy = i == 0 ? -.9f * pulse(.4f, 1.0f, 2.6f, 3.2f, t) : -.22f + .18f * wob(t, 1.2f, i * 2);
            d.hOff = V(0, .03f * sinf(t * 5 + i), .05f * sinf(t * 5 + i));
            if (i == 0) d.beak = talk(t, .2f, 3.8f) * .5f;
            emitDuck(F, i == 0 ? M.C.mom : i == 5 ? M.C.grey : M.C.kids[i - 1], d);
            if (i % 2 == 0 || i == 5)
                wake(F, [=](float tk) { return path(-.6f + tk * .95f + 1.8f - off); }, t, i == 0 ? .22f : .15f, i == 0 ? 5 : 4);
        }
        motes(F, 60, t, V(x0, 1.2f, 2), V(8, 1.4f, 6), .05f, V(.9f, .75f, .4f), 10);
        butterfly(F, V(x0 + 1.4f, 1.9f + .25f * sinf(t * 2.2f), 4.4f), 1.7f, .15f, t);
    };
}

static void s09(Film& M) {
    gShore = 2;
    Engine& E = M.E;
    Stage S(E, SUMMER, f2{0, 2});
    Light L = lSummer(V(-.62f, .50f, -.30f));
    L.sunCol = V(1.45f, 1.08f, .66f);
    S.sky(L);
    PalSet p = S.pal;
    Hf h = [](float x, float z) {
        return .05f * noise(V(x, 2, z)) + sat((fabsf(z + 14) - 12) / 20) * 0;
    };
    E.place(E.add(terrain(
                h,
                [=](float x, float z) {
                    float g = sstep(.42f, .6f, noise(V(x * .35f, 6, z * .35f)) + .035f * std::max(0.f, simd_length(f2{x, z}) - 5));
                    f3 d = cmix(hex(0xC9A070), hex(0xE3C490), noise(V(x * 1.2f, 1, z * 1.2f)));
                    return cmix(d, cmix(p.g1, p.g2, noise(V(x, 1, z))), g);
                },
                f2{0, 2}, 110, 150000, .5f, 9)),
            mI());
    S.makeTrees();
    S.ridges(7);
    for (int i = 0; i < 12; i++) {
        float a = -1.25f + i * .23f;
        float R = 20 + S.r.f() * 9;
        S.treeAt([](float, float) { return 0.f; }, sinf(a) * R, -cosf(a) * R, S.r.r(.8f, 1.2f));
    }
    S.grassField(h, [](float x, float z) { return z < -5.4f || fabsf(x) > 6.5f ? .9f : .10f; }, 1500, 26, .5f, 2);
    S.flowerField(h, 260, 14, [](float x, float z) { return z < -5.2f || fabsf(x) > 6 ? 1 : 0; });
    f3 wd = hex(0xB58A5E), wk = hex(0x6A4A3E), wl = hex(0xE8C898);
    int post = E.add(boxPart(V(.13f, .95f, .13f), wd, wk, wl, 500, .5f, .08f, V(0, 1, 0), 61)),
        rail = E.add(boxPart(V(1.35f, .10f, .05f), wd, wk, wl, 700, .7f, .08f, V(1, 0, 0), 62));
    for (int i = -6; i <= 6; i++) {
        float x = i * 2.5f;
        E.place(post, mT(V(x, .85f, -5.0f)) * mRz(S.r.g() * .06f));
        if (i < 6)
            for (int k = 0; k < 2; k++) E.place(rail, mT(V(x + 1.25f, .75f + k * .65f, -4.95f)) * mRz(S.r.g() * .05f));
    }
    f3 br = hex(0xB4453A), bk = hex(0x5A2030), bl = hex(0xE08060);
    int wall = E.add(boxPart(V(4.6f, 2.5f, 3), br, bk, bl, 9000, 1.3f, .20f, V(0, 1, 0), 63)),
        roof = E.add(boxPart(V(5.2f, .22f, 2.7f), hex(0xD9B45E), hex(0x7A5230), hex(0xF6E09A), 7000, 1.0f, .16f, V(0, 0, 1), 64)),
        door = E.add(boxPart(V(1.1f, 1.6f, .1f), hex(0x4A2A2E), hex(0x20121C), hex(0x7A4A40), 900, .9f, .16f, V(0, 1, 0), 65)),
        trim = E.add(boxPart(V(.10f, 1.7f, .08f), hex(0xF4EAD4), hex(0xA89AA8), V(1), 300, .6f, .08f, V(0, 1, 0), 66));
    m4 B = mT(V(-8.2f, 0, -10.5f)) * mRy(.42f);
    E.place(wall, B * mT(V(0, 2.5f, 0)));
    E.place(roof, B * mT(V(0, 6.1f, 1.95f)) * mRx(.72f));
    E.place(roof, B * mT(V(0, 6.1f, -1.95f)) * mRx(-.72f));
    E.place(door, B * mT(V(.6f, 1.6f, 3.0f)));
    for (float x : {-.6f, 1.8f}) E.place(trim, B * mT(V(x, 1.7f, 3.1f)));
    {
        Part P;
        Rng r(8);
        Pal c = {hex(0xE8C056), hex(0xC9923A), hex(0xFBE08A)};
        append(P.m, sphereMesh(V(0, .2f, 0), V(1.9f, 1.75f, 1.9f), 18, 10, hex(0x8A5A2A)));
        for (int i = 0; i < 6000; i++) {
            f3 d = norm(V(r.g(), fabsf(r.g()), r.g()));
            GStroke s = mk(V(0, .2f, 0) + d * V(2, 1.85f, 2), d, V(r.g() * .6f, -1, r.g() * .6f), jitter(pick(c, r), r, .1f, .1f), .55f,
                           .045f, B_STREAK, 0, r.f());
            s.bias = r.f() * .05f;
            P.s.push_back(s);
        }
        int hay = E.add(P);
        E.place(hay, mT(V(6.6f, 0, -7.6f)));
        E.place(hay, mT(V(9.4f, 0, -8.6f)) * mS(.8f));
    }
    M.needGrey();
    M.needHens();
    needAir(E, 0);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.eye = V(1.0f - t * .10f, 1.45f, 7.2f - t * .10f) + hand(t, .015f);
        F.look = V(0, 1.22f, 0);
        F.fov = 38;
        float sh = ease(3.4f, 5.4f, t);
        struct H {
            f3 p;
            float y;
            int m;
            float s;
        };
        H hs[4] = {{V(-2.05f, 0, .35f), 1.15f, 0, 1},
                   {V(2.10f, 0, .15f), -1.2f, 1, 1.02f},
                   {V(-.95f, 0, -1.9f), .45f, 1, .95f},
                   {V(1.15f, 0, -2.1f), -.42f, 0, .98f}};
        for (int i = 0; i < 4; i++) {
            DuckPose d;
            float la = std::max(talk(t, 3.6f + i * .07f, 5.3f), talk(t, 5.5f + i * .07f, 7.4f));
            float lg = pulse(2.0f, 2.4f, 7.4f, 7.9f, t);
            d.pos = hs[i].p + V(0, .05f * fabsf(sinf(t * 9 + i)) * lg, 0);
            d.yaw = hs[i].y;
            d.s = hs[i].s;
            d.beak = std::max(la, .8f * lg * std::max(0.f, sinf(t * 11 + i * 2)) * (t < 3.5f));
            d.hp = .30f - .45f * lg * std::max(0.f, sinf(t * 4.5f + i * 1.7f));
            d.hr = .15f * wob(t, 2.2f, i * 2);
            d.hOff = V(0, 0, .10f * sinf(t * 4.5f + i));
            d.blink = std::max(blinkAt(t, i * .23f), lg * .35f);
            d.mood = .55f * lg;
            d.wl = d.wr = .28f * lg * fabsf(sinf(t * 9 + i));
            emitDuck(F, hs[i].m ? M.C.hen1 : M.C.hen0, d);
        }
        DuckPose g;
        float in = easeOut(-.6f, 1.6f, t);
        g.pos = V(0, 0, 1.0f + 1.2f * (1 - in));
        g.yaw = mixf(PI * .9f, .1f, ease(1.0f, 2.2f, t));
        g.walk = t * 9;
        g.walkAmp = 1 - ease(1.0f, 1.7f, t);
        g.hy = .55f * sinf(t * 1.9f) * (1 - sh) * ease(1.6f, 2.2f, t);
        g.hp = .48f * sh;
        g.squash = .14f * sh;
        g.hOff = V(0, -.17f, .03f) * sh;
        g.mood = -1.0f * ease(2.8f, 4.2f, t);
        g.ly = -.5f * sh;
        g.blink = std::max(blinkAt(t, .2f, 2.4f), .25f * sh);
        emitDuck(F, M.C.grey, g);
        motes(F, 40, t, V(0, 1.4f, 0), V(5, 1.4f, 4), .035f, V(.8f, .65f, .35f), 11);
    };
}

static void s10(Film& M) {
    gShore = 1;
    Stage S(M.E, SUMMER, f2{0, 3});
    Light L = lSunset();
    L.sunDir = V(-.70f, .22f, .50f);
    L.sky.glowDir = L.sunDir;
    S.lanes = {{f2{.4f, 1.3f}, f2{.4f, -1.0f}, 3.4f, 3.4f}};
    S.treeLine(pondH, 0, 9, 34, [](float, float) { return true; });
    S.sky(L);
    S.ground(pondH);
    S.makeTrees();
    S.ridges(6);
    S.treeLine(pondH, 26, 9, 34, [](float x, float z) { return true; });
    S.grassField(pondH, [](float x, float z) { return .95f; }, 3000, 24, .55f, .8f);
    S.flowerField(pondH, 700, 13, [](float x, float z) { return z < 2.6f ? 0.f : 1; });
    S.water(V(1, 0, 0), 60000, .26f);
    M.needGrey();
    needAir(M.E, 0);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        float x = -1.2f + t * .55f;
        F.waterAmp = .02f;
        F.eye = V(x * .8f - 1.2f, 1.45f, -5.2f) + hand(t, .012f);
        F.look = V(x * .8f - .15f, .80f, 1.2f);
        F.fov = 33;
        DuckPose g;
        g.pos = V(x, std::max(-.02f, pondH(x, 1.0f)), 1.0f);
        g.yaw = PI - 1.05f;
        g.walk = t * 5.2f;
        g.walkAmp = .75f;
        g.hp = .40f;
        g.hOff = V(0, -.15f, .05f);
        g.mood = -1.5f;
        g.ly = -.6f;
        g.blink = std::max(blinkAt(t, .2f, 2.6f), .28f);
        g.squash = .05f;
        emitDuck(F, M.C.grey, g);
        motes(F, 50, t, V(x, 1.2f, 3), V(5, 1.4f, 4), .04f, V(1.0f, .5f, .25f), 12);
    };
}

static void mirrorSet(Film& M, Stage& S, const Light& L, int trees = 26) {
    gShore = 1;
    S.sky(L);
    S.ground(pondH);
    S.makeTrees();
    S.ridges(7);
    S.treeLine(pondH, trees, 9, 34, [](float x, float z) { return true; });
    S.grassField(pondH, [](float x, float z) { return fabsf(x) < .9f && z < 1.2f ? 0.f : .95f; }, 3000, 22, .55f, .2f);
    S.flowerField(pondH, 520, 12, [](float x, float z) { return fabsf(x) < 1.2f ? 0.f : 1; });
    for (auto p : {f2{-2.7f, .1f}, f2{-3.6f, .3f}, f2{-4.5f, -.1f}, f2{2.9f, .2f}, f2{3.9f, 0}, f2{5.1f, .3f}, f2{-6, .2f}, f2{6.6f, .1f}})
        S.reed(p.x, p.y, S.r.r(.75f, 1.05f));
    S.water(V(1, 0, 0), 60000, .26f);
    needAir(M.E, 0);
}

static void s11(Film& M) {
    Stage S(M.E, SUMMER, f2{0, -1});
    Light L = lSunset();
    L.sunDir = V(.55f, .24f, .75f);
    L.sky.glowDir = L.sunDir;
    L.sunCol = V(1.55f, .82f, .46f);
    L.waterF = .70f;
    L.deep = V(.12f, .12f, .22f);
    mirrorSet(M, S, L);
    M.needGrey();
    S.lilies(16, [](float x, float z) { return z < -1.5f && fabsf(x) > 1.8f && z > -6; });
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .016f;
        F.waterDistort = .05f;
        F.eye = V(.50f - t * .05f, 1.30f - t * .02f, -5.6f + t * .10f) + hand(t, .008f);
        F.look = V(0, -.12f, -.2f);
        F.fov = 42;
        float y = pondH(0, .55f);
        DuckPose g;
        g.pos = V(0, std::max(-.04f, pondH(0, -.12f)), -.12f);
        g.yaw = PI + .10f;
        float dn = ease(.2f, 1.6f, t);
        g.pitch = .16f * dn;
        g.hp = .62f * dn;
        g.hOff = V(0, -.20f, .14f) * dn;
        g.mood = -1.9f;
        g.ly = -.7f * dn;
        g.blink = std::max(blinkAt(t, .5f, 2.7f), .15f);
        g.hr = .08f * sinf(t * .9f);
        g.breath = sinf(t * 1.7f);
        emitDuck(F, M.C.grey, g);
        float d0 = 4.35f, u = t - d0;
        if (u > -.95f && u < 0) {
            float k = (u + .95f) / .95f; /* 泪滴从下眼睑慢慢滑下，再落进水里 */
            face(F, PR.drop, V(.09f, mixf(.80f, .02f, k * k * k), mixf(-1.32f, -1.05f, k)), .050f * ease(0, .25f, k), V(.60f, .82f, 1.10f));
        }
        if (u > 0)
            for (int i = 0; i < 4; i++) {
                float a = u - i * .22f;
                if (a > 0) F.rings.push_back({.06f, -.95f, a * .85f, .30f * expf(-a * .9f)});
            }
        motes(F, 36, t, V(0, 1.2f, 0), V(5, 1.2f, 3), .04f, V(1.0f, .5f, .25f), 13);
    };
}

static void s12(Film& M) {
    Stage S(M.E, SUMMER, f2{0, -1});
    Light L = lSunset();
    L.sunDir = V(-.80f, .22f, -.42f);
    L.sky.glowDir = L.sunDir;
    mirrorSet(M, S, L, 20);
    M.needGrey();
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.wind = .8f;
        float y = std::max(.02f, pondH(0, .8f));
        F.eye = V(-1.5f - t * .05f, y + 1.42f, -2.7f + t * .04f) + hand(t, .008f);
        F.look = V(.12f, y + .98f + .03f * t, .75f);
        F.fov = 30;
        float up = ease(1.0f, 2.8f, t);
        DuckPose g;
        g.pos = V(0, y, .8f);
        g.yaw = PI + .75f;
        g.hp = mixf(.35f, -.02f, up);
        g.hy = mixf(0, .16f, up);
        g.hOff = V(0, mixf(-.10f, .05f, up), 0);
        g.mood = mixf(-.9f, .15f, up);
        g.ly = mixf(-.5f, .55f, up);
        g.lx = .2f * up;
        g.blink = std::max(blinkAt(t, .35f, 2.2f), pulse(.9f, 1.1f, 1.2f, 1.45f, t));
        g.breath = sinf(t * 1.9f);
        emitDuck(F, M.C.grey, g);
        motes(F, 60, t, V(0, 1.4f, 0), V(4, 1.4f, 3), .04f, V(1.0f, .55f, .28f), 14);
    };
}

static void s13(Film& M) {
    gShore = 2;
    Engine& E = M.E;
    Stage S(E, SUMMER, f2{0, 4});
    Light L = lNight();
    L.sunDir = V(.16f, .30f, -.94f);
    L.sky.glowDir = L.sunDir;
    S.sky(L);
    E.place(E.add(disc(V(.13f, .215f, -.97f), 395, 46, hex(0xFFF8E0), hex(0xEBD9A4), V(.34f, .36f, .42f), 2.8f, 9)), mI(), V(1), false);
    PalSet p = S.pal;
    auto path = [](float z) {
        return .9f + 1.1f * sinf(z * .22f) * sat((6 - z) * .2f);
    };
    Hf h = [=](float x, float z) {
        return .10f * noise(V(x * .5f, 2, z * .5f)) + 1.6f * sat((-z - 6) / 26) + .5f * sat((fabsf(x - path(z)) - 2) / 6);
    };
    E.place(E.add(terrain(
                h,
                [=](float x, float z) {
                    float d = fabsf(x - path(z));
                    return cmix(cmix(hex(0xB79A78), hex(0xD6BC94), noise(V(x * 2, 1, z * 2))), cmix(p.g1, p.g2, noise(V(x, 1, z))),
                                sstep(.45f, 1.0f, d + .3f * noise(V(x * 2, 5, z * 2))));
                },
                f2{0, 4}, 120, 150000, .5f, 9)),
            mI());
    S.makeTrees();
    S.ridges(8);
    for (int i = 0; i < 14; i++) {
        float a = (i < 7 ? -1.f : 1.f) * (.42f + .13f * (i % 7));
        float R = 17 + S.r.f() * 14;
        S.treeAt(h, sinf(a) * R, 4 - cosf(a) * R, S.r.r(.9f, 1.3f));
    }
    S.grassField(h, [=](float x, float z) { return fabsf(x - path(z)) < .75f ? 0.f : 1.f; }, 4200, 26, .75f, .5f);
    S.flowerField(h, 600, 16, [=](float x, float z) { return fabsf(x - path(z)) < .9f ? 0.f : 1; });
    needEggs(E);
    needAir(E, 0);
    f3 np = V(-2.35f, h(-2.35f, 4.3f), 4.3f);
    E.place(PR.nest, mT(np) * mS(1.12f));
    M.needMom();
    M.needGrey();
    M.needKids(4);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.eye = V(-.35f + t * .05f, 1.75f, 9.6f - t * .12f) + hand(t, .012f);
        F.look = V(-.45f, 1.45f, 0);
        F.fov = 40;
        DuckPose m;
        m.pos = np + V(-.1f, .30f, 0);
        m.yaw = .9f;
        m.sit = true;
        m.blink = 1;
        m.mood = .5f;
        m.hp = .5f;
        m.hy = -.4f;
        m.hOff = V(0, -.26f, -.05f);
        m.breath = sinf(t * 1.3f) * 1.5f;
        emitDuck(F, M.C.mom, m);
        for (int i = 0; i < 3; i++) {
            DuckPose k;
            k.pos = np + V(.55f + .42f * (i - 1), .30f, .95f - .25f * (i == 1 ? -.4f : 1));
            k.yaw = .3f * (i - 1);
            k.sit = true;
            k.blink = 1;
            k.mood = .5f;
            k.hp = .35f;
            k.hOff = V(0, -.13f, 0);
            k.breath = sinf(t * 1.6f + i) * 1.5f;
            k.s = .9f;
            emitDuck(F, M.C.kids[i], k);
        }
        float stop = pulse(1.7f, 2.2f, 3.6f, 4.1f, t), z = 3.6f - .85f * (std::min(t, 1.95f) + std::max(0.f, t - 3.85f));
        float x = path(z);
        DuckPose g;
        g.pos = V(x, h(x, z), z);
        g.yaw = PI + atan2f(path(z - .1f) - x, .1f) * -1.f * .8f;
        g.walk = (std::min(t, 1.95f) + std::max(0.f, t - 3.85f)) * 7.5f;
        g.walkAmp = .9f * (1 - stop);
        g.hy = (1.55f + .15f) * stop;
        g.hp = .10f;
        g.mood = -.7f;
        g.blink = std::max(blinkAt(t, .4f), pulse(2.8f, 2.95f, 3.05f, 3.2f, t));
        g.lx = .5f * stop;
        emitDuck(F, M.C.grey, g);
        motes(F, 70, t, V(0, 1.3f, 1), V(8, 1.2f, 8), .13f, V(.85f, 1.05f, .30f), 15);
        motes(F, 40, t, V(0, 1.5f, 5), V(4, 1.4f, 3), .07f, V(.7f, .95f, .30f), 16);
    };
}

static void s14a(Film& M) {
    gShore = 3;
    Engine& E = M.E;
    Stage S(E, SUMMER, f2{2, 3});
    S.lanes = {{f2{-1, 4.4f}, f2{8, 4.4f}, 2.3f, 2.3f}};
    Light L = lSummer(V(-.35f, .62f, -.60f));
    S.sky(L);
    S.ground(pondH);
    S.makeTrees();
    S.ridges(8);
    for (int i = 0; i < 18; i++) {
        float a = -1.2f + i * .14f, R = 19 + S.r.f() * 16;
        float x = 2 + sinf(a) * R, z = 2 - cosf(a) * R;
        if (shore(x, z) > 1) S.treeAt(pondH, x, z, S.r.r(.8f, 1.2f));
    }
    S.grassField(pondH, [](float x, float z) { return fabsf(z) < .7f ? .25f : 1.f; }, 3600, 24, .55f, .3f);
    S.flowerField(pondH, 1500, 15, [](float x, float z) { return fabsf(z) < .9f ? 0.f : 1; });
    S.water(V(1, 0, 0), 40000, .24f);
    needAir(E, 0);
    needBug(E, hex(0xFFFFFF), hex(0x8FB8F0));
    {
        Part P;
        solid(
            P, [](f3 p) { return sdEll(p, V(.42f, .20f, .34f)) + .05f * (noise(p * 5) - .5f); }, V(-.6f), V(.6f), .05f,
            [](f3 p, f3 n) { return cmix(hex(0x9A94A0), hex(0xD8D0C4), noise(p * 5)); }, hex(0x4A4664), 900, .20f, .08f,
            [](f3, f3) { return V(1, 0, .3f); }, {B_CHUNK, B_FLAT}, 0, 71);
        int st = E.add(P);
        for (int i = 0; i < 26; i++) {
            float z = S.r.r(-9, 5), sd = i & 1 ? 1.5f : -1.5f;
            E.place(st, mT(V(5.2f - .8f * sinf(z * .35f) + sd + S.r.g() * .3f, .02f, z)) * mRy(S.r.f() * 6) * mS(S.r.r(.5f, 1.3f)));
        }
    }
    M.needGrey();
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.wind = .7f;
        float x = .9f + t * 1.25f;
        F.eye = V(x * .92f - .3f, 1.35f, 6.6f) + hand(t, .015f);
        F.look = V(x * .92f + .45f, .85f, 0);
        F.fov = 35;
        float in = sstep(3.5f, 4.2f, x) * (1 - sstep(6.4f, 7.0f, x));
        DuckPose g;
        float y = std::max(-.10f, pondH(x, 0));
        g.pos = V(x, y, 0);
        g.yaw = PI / 2 - .42f;
        g.walk = t * 10;
        g.walkAmp = 1;
        g.hp = -.02f;
        g.hy = -.30f - .25f * sinf(t * 1.4f);
        g.mood = .15f;
        g.blink = blinkAt(t, .4f);
        emitDuck(F, M.C.grey, g);
        if (in > .1f) {
            wake(F, [=](float tk) { return f2{.9f + tk * 1.25f, 0}; }, t, .30f, 5, .28f, 1.0f);
            Rng r(int(t * 8));
            for (int i = 0; i < 10; i++) {
                float a = r.f() * 6.28f;
                face(F, PR.drop, V(x + cosf(a) * r.r(.3f, .8f), r.r(.05f, .5f), sinf(a) * r.r(.2f, .6f)), r.r(.03f, .08f), V(1.1f));
            }
        }
        butterfly(F, V(x + 1.6f + .2f * sinf(t), 1.7f + .2f * sinf(t * 2.6f), .9f), 1.5f, .15f, t);
        motes(F, 40, t, V(x, 1.2f, 0), V(5, 1.2f, 4), .04f, V(.9f, .75f, .4f), 17);
    };
}

// 蜗牛的软体：圆头微微转向镜头，两根触角顶端长眼睛（眼睛由 snailEyes 逐帧画），嘴角带笑；壳另外画
static const f3 SN_H = V(.030f, .300f, .335f), SN_F = norm(V(.68f, 0, .73f)), SN_S = norm(V(.73f, 0, -.68f)); // 头中心、脸的朝向、脸的侧向

static f3 snailTip(int e) {
    return SN_H + SN_S * (e * .066f) + V(0, .190f, 0) + SN_F * .012f;
} // 触角顶端

static void snailBody(Part& P) {
    auto loc = [](f3 p) {
        f3 q = p - SN_H;
        return V(simd_dot(q, SN_S), q.y, simd_dot(q, SN_F));
    };
    Sdf f = [=](f3 p) {
        float d = sdCap(p, V(0, .06f, -.34f), V(0, .07f, .24f), .05f, .085f);
        d = smin(d, sdCap(p, V(0, .08f, .20f), SN_H - V(0, .03f, 0), .080f, .060f), .07f);
        d = smin(d, sdEll(loc(p), V(.086f, .078f, .094f)), .045f);
        for (int e = -1; e <= 1; e += 2) {
            d = smin(d, sdCap(p, SN_H + SN_S * (e * .036f) + V(0, .055f, 0), snailTip(e), .019f, .015f), .030f);
            d = smin(d, simd_length(p - snailTip(e)) - .034f, .018f);
        }
        return d;
    };
    Fn3 col = [=](f3 p, f3 n) {
        f3 q = loc(p);
        f3 c = cmix(hex(0xE8C49A), hex(0xF6DDB8), sstep(.10f, .34f, p.y) * .7f);
        for (int e = -1; e <= 1; e += 2)
            c = cmix(c, hex(0xF0927E), .62f * (1 - sstep(.012f, .034f, simd_length(q - V(e * .058f, -.012f, .064f)))));
        return cmix(c, hex(0x9A6A5C), .10f + .32f * sat(-n.y));
    };
    Fn3 flow = [=](f3 p, f3 n) {
        f3 q = loc(p);
        if (p.y > SN_H.y + .062f) return V(0, -1, 0);
        return cmix(V(0, .25f, 1), SN_F * .8f + V(0, -.6f, 0), sstep(-.10f, .0f, q.y));
    };
    Mesh m = meshSdf(f, V(-.25f, -.1f, -.5f), V(.25f, .60f, .55f), .0085f, [=](f3 p, f3 n) { return col(p, n) * .88f; });
    append(P.m, m);
    Brushing B;
    B.seed = 83;
    B.flags = F_GLOSS;
    B.br = {B_FLAT};
    B.flow = flow;
    B.color = col;
    B.n = 15000;
    B.len = .034f;
    B.wid = .0125f;
    B.lift = .01f;
    B.ang = .10f;
    B.clump = .16f;
    B.val = .022f;
    B.hue = .05f;
    B.size = [=](f3 p, f3) {
        return p.y > SN_H.y + .07f ? .62f : p.y < .14f ? 1.35f : 1.f;
    };
    auto bare = [](f3 p) {
        for (int e = -1; e <= 1; e += 2) {
            f3 q = p - snailTip(e);
            if (simd_length(q) < .055f && simd_dot(norm(q), SN_F) > .12f) return 0.f;
        }
        return 1.f;
    };
    B.mask = [=](f3 p, f3) {
        return bare(p);
    };
    paint(P, m, B); // 触角上的笔触更小；眼睛盖住的地方不铺笔触，免得戳到眼睛前面
    B.seed = 93;
    B.n = 4200;
    B.wid = .007f;
    B.bias = .012f;
    B.color = [=](f3 p, f3 n) {
        return cmix(col(p, n), hex(0xFFF6E2), .42f * sat(n.y + .35f));
    };
    B.mask = [=](f3 p, f3) {
        return bare(p) * sstep(.42f, .60f, noise(p * 14));
    };
    paint(P, m, B);
    for (int i = 0; i < 15; i++) {
        float u = i / 7.f - 1, x = .036f * u, y = -.016f - .017f * (1 - u * u),
              z = .094f * sqrtf(std::max(0.f, 1 - x * x / (.086f * .086f) - y * y / (.078f * .078f)));
        f3 n = norm(SN_S * (x / .0074f) + V(0, y / .0061f, 0) + SN_F * (z / .0088f)), t = norm(SN_S * .036f + V(0, .034f * u, 0));
        GStroke k = mk(SN_H + SN_S * x + V(0, y, 0) + SN_F * z + n * .004f, n, t, hex(0x7A3A34), .0125f, .0068f * (1.15f - .45f * u * u),
                       B_FLAT, 0, .1f + i * .05f);
        k.bias = .05f;
        P.s.push_back(k);
    } // 微笑
}

static void snailEyes(Frame& F, const DuckModel& D, const m4& M, float blink, float lx, float ly) {
    for (int e = -1; e <= 1; e += 2) {
        f3 d = norm(SN_F + V(0, .06f, 0) + SN_S * (e * .10f));
        Inst I;
        I.part = e > 0 ? D.eye : D.eyeL;
        I.M = M * mLook(snailTip(e) + d * .030f, d, V(0, 1, 0)) * mS(V(.037f, .040f, .037f));
        I.shadow = false;
        I.tint = hex(0xF0D0A8);
        I.prm = f4{blink, lx, ly, .35f};
        F.dyn.push_back(I);
    }
}

static void s14b(Film& M) {
    gShore = 2;
    Engine& E = M.E;
    Stage S(E, SUMMER, f2{0, 2});
    Light L = lRain();
    S.lanes = {{f2{.2f, 0}, f2{.8f, 5.8f}, 2.4f, 1.7f}};
    S.sky(L);
    Hf h = [](float x, float z) {
        return .16f * noise(V(x * .5f, 2, z * .5f)) - .02f - .22f * expf(-(powf(x + 1.6f, 2) * .5f + powf(z - 2.0f, 2) * 2.0f));
    };
    PalSet p = S.pal;
    E.place(E.add(terrain(
                h, [=](float x, float z) { return cmix(cmix(p.g2, hex(0x4A7A4A), .4f), p.g1, noise(V(x, 1, z))); }, f2{0, 2}, 100, 130000,
                .5f, 9)),
            mI());
    S.makeTrees();
    S.ridges(7);
    for (int i = 0; i < 14; i++) {
        float a = -1.2f + i * .18f, R = 15 + S.r.f() * 12;
        S.treeAt(h, sinf(a) * R, 2 - cosf(a) * R, S.r.r(.8f, 1.2f));
    }
    S.grassField(
        h,
        [](float x, float z) {
            return (fabsf(x) < 1.3f && fabsf(z) < 1.2f) || (fabsf(x + 1.6f) < 1.4f && fabsf(z - 2) < .8f) ? .05f : 1.f;
        },
        2800, 22, .6f, .3f);
    S.flowerField(h, 300, 11, [](float x, float z) { return fabsf(x) < 2 && z > -1.4f ? 0.f : 1; });
    S.water(V(1, 0, 0), 30000, .2f);
    needAir(E, 0);
    {
        Part P = lily(1, {hex(0x3F8A4A), hex(0x74B04E), hex(0x2F6A48), hex(0xA6CC60)}, 81);
        for (auto& s : P.s) s.flags |= F_TWOSIDED | F_LEAF;
        for (auto& v : P.m.v) {
            v.c = pf3(hex(0x5FA64E) * 2.6f);
            float q = f3(v.p).x * f3(v.p).x + f3(v.p).z * f3(v.p).z;
            v.p.y -= q * .30f;
        }
        for (auto& s : P.s) {
            f3 q = s.p;
            float r2 = q.x * q.x + q.z * q.z;
            s.p.y -= r2 * .30f;
            f3 t = s.t;
            t.y -= (q.x * t.x + q.z * t.z) * .60f;
            s.t = norm(t);
            s.n = norm(V(q.x * .6f, 1, q.z * .6f));
            s.flags |= F_LEAF;
        }
        int lf = E.add(P);
        int stalk =
            E.add(boxPart(V(.05f, 1.15f, .05f), hex(0x5E9A4A), hex(0x2F5A44), hex(0xB4D870), 300, .5f, .05f, V(0, 1, 0), 82, .045f));
        PR.leafA = lf;
        PR.leafB = stalk;
    }
    {
        Part P;
        snailBody(P);
        solid(
            P,
            [](f3 p) {
                f3 q = p - V(0, .27f, -.08f);
                return sdEll(q, V(.15f, .23f, .24f));
            },
            V(-.4f, 0, -.4f), V(.4f, .6f, .3f), .03f,
            [](f3 p, f3) {
                float a = atan2f(p.y - .27f, p.z + .08f), r = simd_length(f2{p.y - .27f, p.z + .08f});
                return sinf(a + r * 34) > 0 ? hex(0xE08A4A) : hex(0xB4543A);
            },
            hex(0x5A2438), 2200, .07f, .03f, [](f3 p, f3) { return V(0, -(p.z + .08f), p.y - .27f); }, {B_FLAT, B_CHUNK}, F_GLOSS, 84);
        PR.bug = E.add(P);
    }
    M.needGrey();
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .03f;
        F.wind = .5f;
        F.eye = V(.9f - t * .06f, 1.15f, 5.8f - t * .10f) + hand(t, .010f);
        F.look = V(.05f, 1.02f, 0);
        F.fov = 34;
        f3 top = V(-.10f + .03f * sinf(t * 1.3f), 2.30f + .03f * sinf(t * 3.1f), -.05f);
        F.add(PR.leafB, mT(V(-.72f, 1.10f, -.35f)) * mRz(-.26f));
        F.add(PR.leafA, mT(top) * mRy(.5f) * mRx(.13f + .02f * sinf(t * 2.7f)) * mRz(-.10f) * mS(V(1.75f, 1.75f, 1.75f)));
        DuckPose g;
        g.pos = V(.05f, .05f, .15f);
        g.yaw = -.25f;
        g.sit = true;
        float lk = pulse(2.2f, 2.8f, 4.2f, 4.8f, t);
        g.hy = mixf(.1f, .85f, lk);
        g.hp = mixf(-.24f, .28f, lk);
        g.hr = .12f * lk;
        g.ly = mixf(.4f, -.2f, lk);
        g.mood = mixf(-.4f, .5f, lk);
        g.squash = .05f + .012f * sinf(t * 22) * (1 - lk);
        g.blink = blinkAt(t, .7f, 2.1f);
        emitDuck(F, M.C.grey, g);
        m4 sn = mT(V(1.15f, .06f, .75f)) * mRy(-1.35f + .2f * lk) * mS(V(1, 1 + .03f * sinf(t * 3), 1));
        F.add(PR.bug, sn);
        Rng r(4);
        for (int i = 0; i < 620; i++) {
            float x = r.r(-9, 9), z = r.r(-8, 4.6f), sp = r.r(11, 14), y = wrapf(r.r(0, 9) - t * sp, 0, 9);
            if (powf(x + .1f, 2) + powf(z, 2) < 3.2f && y < 2.2f) continue;
            f3 p = V(x + .06f * y, y, z);
            F.add(PR.rain, mLook(p, F.eye - p, V(0, 1, 0)) * mRz(PI / 2 - .06f) * mS(.62f), V(1), .42f, {0, 0, 0, 0}, 0, false);
        }
        for (int i = 0; i < 7; i++) {
            float a = i * .9f + .3f, ph = r.f(), u = fmodf(t * 1.1f + ph, 1.f);
            f3 e = top + V(cosf(a) * 1.68f, -.86f, sinf(a) * 1.68f);
            face(F, PR.drop, e - V(0, u * u * 1.6f, 0), .06f, V(1.15f));
        }
        for (int i = 0; i < 20; i++) {
            float T = .55f, u = fmodf(t + r.f() * T, T), k = floorf((t + i * .13f) / T);
            f2 q = f2{-1.6f + (h3(i, (int)k, 1) - .5f) * 2.2f, 2.0f + (h3(i, (int)k, 2) - .5f) * 1.0f};
            F.rings.push_back({q.x, q.y, u * .7f, .16f * (1 - u / T)});
        }
        snailEyes(F, M.C.grey, sn, blinkAt(t, 1.3f, 2.7f), -.30f, .30f);
    };
}

#include "shots2.hpp"
