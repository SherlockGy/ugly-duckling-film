// 秋、冬、春与尾声分镜
#pragma once

static Light lAutumn(f3 sun = V(-.60f, .36f, -.50f)) {
    Light L = lSummer(sun);
    L.sunCol = V(1.55f, 1.04f, .56f);
    L.top = V(.34f, .44f, .74f);
    L.mid = V(.62f, .62f, .70f);
    L.hor = V(1.0f, .78f, .46f);
    L.ground = V(.30f, .18f, .08f);
    L.fog = V(.98f, .82f, .56f);
    L.deep = V(.16f, .20f, .20f);
    L.sky.top = hex(0x5E9CCB);
    L.sky.mid = hex(0xB9D2D6);
    L.sky.hor = hex(0xFFDF9C);
    L.sky.cloudL = hex(0xFFF4DE);
    L.sky.cloudD = hex(0xC4B4D4);
    L.sky.cover = .36f;
    return L;
}

static void leafRain(Frame& F, int n, float t, f3 c, f3 half, float s0 = .10f, float s1 = .17f) {
    drift(F, PR.leaves, n, t, c, half, V(.45f, -.62f, .1f), .35f, s0, s1, 2.2f, 31);
}

static void floatLeaves(Stage& S, int n, float x0, float x1, float z0, float z1) {
    for (int i = 0; i < n; i++) {
        float x = S.r.r(x0, x1), z = S.r.r(z0, z1);
        if (shore(x, z) > -.2f) continue;
        S.E.place(PR.leaves[i % PR.leaves.size()], mT(V(x, .015f, z)) * mRy(S.r.f() * 6.28f) * mRx(-PI / 2) * mS(S.r.r(.12f, .24f)), V(1),
                  false, F_DECAL);
    }
}

static Part puff(uint64_t seed, f3 lit, f3 sh) {
    Part P;
    P.proxy = false;
    Rng r(seed);

    struct B {
        f3 c;
        float r;
    };

    std::vector<B> bs;
    for (int i = 0; i < 9; i++) bs.push_back({V(r.r(-1.7f, 1.7f), r.r(-.12f, .45f), r.r(-.7f, .7f)), r.r(.55f, 1.0f)});
    for (auto& b : bs) append(P.m, sphereMesh(b.c, V(b.r * .82f, b.r * .60f, b.r * .82f), 12, 8, cmix(lit, sh, .55f)));
    for (int i = 0; i < 2600; i++) {
        auto& b = bs[r.u() % bs.size()];
        f3 d = norm(V(r.g(), r.g(), r.g()));
        if (d.y < -.55f) continue;
        f3 c = cmix(sh, lit, sstep(-.45f, .55f, d.y + .25f * r.g()));
        f3 t = simd_cross(d, V(r.g() * .3f, 1, r.g() * .3f));
        GStroke s = mk(b.c + d * b.r * V(.92f, .70f, .92f), d, t, jitter(c, r, .02f, .05f), r.r(.30f, .60f), r.r(.14f, .26f),
                       r.f() < .5f ? B_BLOB : B_DAB, F_NOSHADOW | F_TWOSIDED, r.f());
        s.bias = r.f() * .1f;
        P.s.push_back(s);
    }
    return P;
}

// 飞行中的天鹅：身体平直、脖子前伸
static SwanPose flying(f3 p, float yaw, float t, float ph, float s) {
    SwanPose w;
    float a = t * 5.0f + ph;
    w.pos = p + V(0, -.16f * sinf(a) * s, 0);
    w.yaw = yaw;
    w.s = s;
    w.swim = false;
    w.open = 1;
    w.flap = .12f + .52f * sinf(a);
    w.flap2 = -.08f + .50f * sinf(a - 1.15f);
    w.pitch = -.05f;
    w.head = V(0, .52f + .05f * sinf(a + 1), 2.95f);
    w.n1 = V(0, .10f, .75f);
    w.n2 = V(0, .02f, -.75f);
    w.legs = 1;
    return w;
}

static SwanPose calm(f3 p, float yaw, float t, float ph, float s) {
    SwanPose w;
    w.pos = p + V(0, .02f * sinf(t * 1.7f + ph), 0);
    w.yaw = yaw;
    w.s = s;
    w.roll = .015f * sinf(t * 1.3f + ph);
    w.head = V(0, 2.05f + .04f * sinf(t * 1.1f + ph), 1.30f + .05f * sinf(t * .9f + ph));
    w.blink = blinkAt(t, ph * .17f, 3.4f);
    return w;
}

static void scarfOn(Frame& F, int part, f3 c, float yaw, float R, float r, float t, float drop = 1) {
    std::vector<f3> q;
    m4 m = mT(c) * mRy(yaw);
    for (int i = 0; i <= 18; i++) {
        float a = i / 18.f * 2 * PI;
        q.push_back(mp(m, V(sinf(a) * R, .04f * cosf(a * 2), cosf(a) * R)));
    }
    emitScarf(F, part, q, r, 1.1f);
    std::vector<f3> u;
    for (int i = 0; i <= 6; i++) {
        float k = i / 6.f;
        u.push_back(
            mp(m, V(R * .45f + .10f * k + .03f * sinf(t * 2.2f + k * 3), -.02f - .62f * k * drop, R * .92f + .16f * sinf(k * 2.2f))));
    }
    emitScarf(F, part, u, r * .95f, .5f);
}

// ---------- 秋 ----------
static void s15(Film& M) {
    Engine& E = M.E;
    Stage S(E, AUTUMN, f2{0, 17});
    Light L = lAutumn();
    needAir(E, 0);
    S.sky(L);
    S.ground(pondH);
    S.makeTrees();
    S.ridges();
    S.treeLine(pondH, 50, 3, 26, [&](float x, float z) { return z < 6 && !(z > -4 && fabsf(x) < 20); });
    S.treeAt(pondH, -18, 2, 1.3f, 0);
    S.treeAt(pondH, 18.5f, -2, 1.2f, 1);
    S.grassField(pondH, nestClear, 2600, 34, .5f, 1.6f);
    S.reedRing(46, [](float x, float z) { return z < 8 || fabsf(x) > 6; });
    for (auto p : {f2{-5.6f, 13.4f}, f2{-6.6f, 13.9f}, f2{6.4f, 13.6f}, f2{7.4f, 13.2f}}) S.reed(p.x, p.y, 1.0f);
    floatLeaves(S, 420, -16, 16, -10, 14);
    S.water(V(1, 0, 0));
    M.needGrey();
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.eye = V(1.2f - t * .12f, 2.5f, 17.6f - t * .28f) + hand(t, .02f);
        F.look = V(0, 1.75f, 2);
        F.fov = 38;
        F.paint = .02f + t / 1.35f;
        if (F.paint > 1.72f) F.paint = 9;
        F.paintC = {0, 8};
        F.paintR = 26;
        auto path = [](float u) {
            return f2{-1.9f + u * .42f, 9.0f};
        };
        f2 q = path(t);
        DuckPose d;
        d.pos = V(q.x, .02f * sinf(t * 2), q.y);
        d.yaw = PI / 2 - .35f;
        d.swim = true;
        d.s = 1.12f;
        d.hp = .12f;
        d.mood = -.4f;
        d.blink = blinkAt(t, .3f);
        emitDuck(F, M.C.grey, d);
        wake(F, path, t, .15f, 4, .6f, .6f);
        leafRain(F, 90, t, V(0, 4, 8), V(12, 5, 8));
    };
}

struct FlockAt {
    f3 p;
    float ph;
};

static std::vector<FlockAt> vee(int n, float gap) {
    std::vector<FlockAt> r;
    for (int i = 0; i < n; i++) {
        int k = (i + 1) / 2, sd = i & 1 ? 1 : -1;
        r.push_back({V(sd * k * gap, -.10f * k, -k * gap * .85f), i * 1.1f});
    }
    return r;
}

static void s16(Film& M) {
    Engine& E = M.E;
    Stage S(E, AUTUMN, f2{0, 14});
    Light L = lSunset();
    L.sunDir = V(.30f, .13f, -.94f);
    L.sky.glowDir = L.sunDir;
    L.fogD = .005f;
    needAir(E, 0);
    S.sky(L);
    E.place(E.add(disc(V(.28f, .10f, -.95f), 398, 26, hex(0xFFF0C0), hex(0xFFB860), V(.55f, .30f, .16f), 3.0f, 12)), mI(), V(1), false);
    S.ground(pondH);
    S.makeTrees();
    S.ridges(7);
    S.treeLine(pondH, 46, 3, 26, [&](float x, float z) { return z < 6 && !(z > -4 && fabsf(x) < 20); });
    S.grassField(pondH, nestClear, 1800, 30, .5f, 1.6f);
    S.reedRing(40, [](float x, float z) { return z < 8 || fabsf(x) > 7; });
    floatLeaves(S, 260, -14, 14, -8, 12);
    S.water(V(1, 0, 0));
    M.needSwans(false, true);
    auto fl = vee(7, 3.4f);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .03f;
        float u = t / 8;
        f3 lead = mixv(V(-12, 9.6f, -12), V(13.5f, 11.8f, -5.5f), u);
        F.eye = V(.0f + t * .10f, 2.1f, 15.5f) + hand(t, .015f);
        F.look = V(-1.5f + t * .45f, 7.9f + .16f * t, -10);
        F.fov = 44;
        float yaw = atan2f(25.5f, 6.5f);
        for (auto& a : fl) {
            f3 p = lead + mv(mRy(yaw), a.p);
            SwanPose w = flying(p, yaw, t, a.ph, 1.05f);
            w.tint = V(1.18f);
            emitSwan(F, M.C.swan, w);
        }
        leafRain(F, 40, t, V(0, 4, 8), V(10, 5, 6));
    };
}

static void s17(Film& M) {
    Engine& E = M.E;
    gShore = 0;
    Stage S(E, AUTUMN, f2{0, 0});
    Light L = lSunset();
    L.sunDir = V(-.55f, .16f, -.82f);
    L.sky.glowDir = L.sunDir;
    L.fogD = .006f;
    needAir(E, 0);
    S.sky(L);
    E.place(E.add(disc(V(-.50f, .11f, -.86f), 398, 24, hex(0xFFF0C0), hex(0xFFB860), V(.55f, .30f, .16f), 3.0f, 12)), mI(), V(1), false);
    S.ground(pondH);
    S.makeTrees(60000);
    S.ridges(9);
    S.treeLine(pondH, 170, 1.5f, 46, [](float, float) { return true; });
    S.water(V(1, 0, 0), 40000, .8f);
    int pf[3];
    for (int i = 0; i < 3; i++) pf[i] = E.add(puff(900 + i, hex(0xFFD9B8), hex(0xB07AA8)));
    M.needSwans(false, true);
    std::vector<FlockAt> fl = {{V(0, 0, 0), 0},
                               {V(3.4f, .5f, -2.8f), 1.1f},
                               {V(7.2f, -.1f, -5.4f), 2.3f},
                               {V(10.8f, .7f, -8.4f), 3.6f},
                               {V(6.4f, .9f, 3.2f), 4.4f}};
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        f3 lead = V(-9 + t * 3.2f, 15.4f, 0);
        float yaw = PI / 2 + .10f;
        F.eye = lead + V(4.2f - t * .30f, 1.3f, 11.6f - t * .15f) + hand(t, .05f);
        F.look = lead + V(-.9f, .15f, -.5f);
        F.fov = 40;
        for (int i = 0; i < 5; i++) {
            f3 o = fl[i].p;
            SwanPose w = flying(lead + mv(mRy(yaw), o), yaw, t, fl[i].ph, 1);
            float b = std::max(pulse(3.15f, 3.3f, 3.7f, 3.95f, t - i * .04f), pulse(4.2f, 4.35f, 4.85f, 5.15f, t - i * .04f));
            w.beak = b * 3.2f;
            w.hp = -.10f * b;
            w.hy = -.22f;
            w.mood = .35f;
            w.blink = blinkAt(t, i * .3f);
            emitSwan(F, M.C.swan, w);
        }
        Rng r(6);
        for (int i = 0; i < 16; i++) {
            f3 p = V(r.r(-46, 46), r.r(9.5f, 12.8f), r.r(-48, -13));
            F.add(pf[i % 3], mT(p) * mS(V(3.4f, 1.6f, 2.0f) * r.r(.7f, 1.4f)), V(1), .92f, {0, 0, 0, 0}, 0, false);
        }
    };
}

static void s18(Film& M) {
    Engine& E = M.E;
    Stage S(E, AUTUMN, f2{0, 9});
    Light L = lSunset();
    L.sunDir = V(.62f, .22f, .55f);
    L.sky.glowDir = V(-.4f, .2f, -.8f);
    needAir(E, 0);
    S.sky(L);
    S.ground(pondH);
    S.makeTrees();
    S.ridges(7);
    S.treeLine(pondH, 46, 3, 26, [&](float x, float z) { return z < 4; });
    S.reedRing(40, [](float x, float z) { return z < 4; });
    floatLeaves(S, 420, -9, 9, -6, 11);
    S.water(V(1, 0, 0));
    M.needGrey();
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .03f;
        F.eye = V(-.55f + t * .03f, 1.55f, 11.6f - t * .20f) + hand(t, .008f);
        F.look = V(.02f, .92f + .02f * t, 6);
        F.fov = 28;
        float up = ease(.3f, 1.3f, t);
        DuckPose d;
        d.pos = V(0, .02f * sinf(t * 1.8f), 6);
        d.yaw = .15f;
        d.swim = true;
        d.hp = -.02f * up;
        d.hy = -.62f + 1.02f * ease(2.0f, 4.0f, t);
        d.hr = .10f * pulse(3.0f, 3.6f, 5, 5.6f, t);
        d.ly = .55f * up;
        d.lx = -.5f + .7f * ease(2.0f, 4.0f, t);
        d.mood = -.12f;
        d.blink = pulse(1.5f, 1.6f, 1.66f, 1.8f, t) + pulse(4.3f, 4.4f, 4.46f, 4.6f, t);
        d.hOff = V(0, .06f * up, .02f);
        f3 hc = emitDuck(F, M.C.grey, d);
        if (t > 2.6f) {
            float k = ease(2.6f, 4.6f, t);
            f3 from = hc + V(1.4f, 2.2f, .2f), to = hc + V(.03f, .455f, .10f);
            f3 p = mixv(from, to, k) + V(.25f * sinf(k * 9) * (1 - k), 0, 0);
            F.add(PR.leaves[1], mT(p) * mRy(k * 5) * mRx(mixf(.8f, .10f, k)) * mS(.34f));
        }
        if (t < 3) wake(F, [](float) { return f2{0, 6}; }, t, .10f, 3, .9f, .6f);
        leafRain(F, 44, t, V(0, 2.2f, 5), V(5, 2.8f, 4), .09f, .15f);
    };
}

static void meadowA(Film& M, Stage& S, const Light& L) {
    gShore = 2;
    Engine& E = M.E;
    needAir(E, 0);
    S.sky(L);
    Hf h = [](float x, float z) {
        return .12f * noise(V(x * .4f, 2, z * .4f));
    };
    PalSet p = S.pal;
    E.place(E.add(terrain(
                h,
                [=](float x, float z) {
                    f3 g = cmix(p.g1, p.g2, noise(V(x, 1, z)));
                    if (noise(V(x * 1.3f, 7, z * 1.3f)) > .60f) g = cmix(g, Stage::pick0(p.leaf, x, z), .8f);
                    return g;
                },
                S.cam, 130, 160000, .5f, 9)),
            mI());
    S.makeTrees();
    S.ridges(8);
}

static void s19a(Film& M) {
    Engine& E = M.E;
    Stage S(E, AUTUMN, f2{7, 2});
    Light L = lSunset();
    L.sunDir = V(.70f, .24f, .30f);
    L.sky.glowDir = V(.8f, .15f, -.5f);
    S.lanes = {{f2{-4, 1.6f}, f2{20, 1.6f}, 2.9f, 2.9f}};
    std::vector<FlockAt> gl = {{V(0, 0, 0), 0},
                               {V(3.4f, .9f, -3.6f), 1.1f},
                               {V(7.2f, .1f, -6.8f), 2.3f},
                               {V(6.0f, 1.7f, -11.0f), 3.6f},
                               {V(-2.4f, 1.3f, -8.2f), 4.4f}};
    meadowA(M, S, L);
    for (int i = 0; i < 15; i++)
        S.treeAt([](float, float) { return 0.f; }, -22 + i * 5.2f + S.r.g(), -26 - S.r.f() * 16, S.r.r(.85f, 1.2f));
    S.treeAt([](float, float) { return 0.f; }, -5.5f, -9.5f, 1.0f, 0);
    S.treeAt([](float, float) { return 0.f; }, 17.5f, -11, 1.05f, 1);
    S.grassField([](float x, float z) { return .12f * noise(V(x * .4f, 2, z * .4f)); }, [](float, float) { return 1; }, 3400, 24, .5f, 0);
    M.needGrey();
    M.needSwans(false, true);
    auto fl = vee(7, 3.0f);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        float x = -1.5f + t * 2.05f;
        F.eye = V(x + .9f, 1.35f, 7.2f) + hand(t, .03f) + V(0, .03f * sinf(t * 13), 0);
        F.look = V(x + .75f, 1.85f, 0);
        F.fov = 39;
        DuckPose d;
        float j = 0;
        for (float k : {2.4f, 3.5f, 4.6f}) j = std::max(j, .62f * sinf(sat((t - k) / .62f) * PI));
        d.pos = V(x, .06f + j, 0);
        d.yaw = PI / 2 - .38f;
        d.walk = t * 14;
        d.walkAmp = j > .05f ? .4f : 1.1f;
        d.pitch = -.10f;
        d.hp = -.22f;
        d.hy = -.05f;
        d.hOff = V(0, .03f, .08f);
        d.ly = .5f;
        float fp = sinf(t * 21);
        d.wl = d.wr = .85f + .25f * fp;
        d.wf = .35f * fp;
        d.beak = std::max(talk(t, .4f, 1.0f), talk(t, 1.15f, 1.9f));
        d.mood = -.15f;
        emitDuck(F, M.C.grey, d);
        f3 lead = V(x + 7.4f + t * .9f, 8.7f + t * .22f, -23 - t * .8f);
        for (auto& a : gl) emitSwan(F, M.C.swan, flying(lead + mv(mRy(PI / 2 + .3f), a.p), PI / 2 + .3f, t, a.ph, 1.0f));
        leafRain(F, 60, t, V(x, 2.4f, 0), V(7, 3, 5), .09f, .15f);
        if (j < .05f) {
            Rng r(int(t * 9));
            for (int i = 0; i < 4; i++)
                F.add(PR.leaves[i],
                      mT(V(x - .5f - r.f() * .7f, .15f + r.f() * .4f, r.g() * .3f)) * mRy(r.f() * 6) * mRx(r.f() * 6) * mS(.13f), V(1), 1,
                      {0, 0, 0, 0}, 0, false);
        }
    };
}

static void s19b(Film& M) {
    Engine& E = M.E;
    Stage S(E, AUTUMN, f2{0, 4});
    Light L = lSunset();
    L.sunDir = V(.05f, .16f, -.98f);
    L.sky.glowDir = L.sunDir;
    S.lanes = {{f2{0, 0}, f2{.4f, 7}, 1.9f, 1.6f}};
    meadowA(M, S, L);
    E.place(E.add(disc(V(.04f, .115f, -.99f), 398, 34, hex(0xFFF2C8), hex(0xFFB458), V(.60f, .34f, .16f), 3.0f, 12)), mI(), V(1), false);
    for (int i = 0; i < 14; i++) {
        float a = (i < 7 ? -1.f : 1.f) * (.40f + .13f * (i % 7)), R = 18 + S.r.f() * 16;
        S.treeAt([](float, float) { return 0.f; }, sinf(a) * R, 4 - cosf(a) * R, S.r.r(.9f, 1.3f));
    }
    S.grassField([](float x, float z) { return .12f * noise(V(x * .4f, 2, z * .4f)); }, [](float, float) { return 1; }, 3400, 24, .55f,
                 .4f);
    M.needGrey();
    M.needSwans(false, true);
    auto fl = vee(7, 3.2f);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.eye = V(.75f - t * .03f, 1.35f, 6.6f + t * .16f) + hand(t, .010f);
        F.look = V(.08f, 1.55f, 0);
        F.fov = 34;
        DuckPose d;
        float fall = ease(.35f, .75f, t);
        float hop = .8f * (1 - ease(0, .5f, t));
        d.pos = V(-.35f, .05f + hop, 0);
        d.yaw = PI + .22f;
        d.sit = fall > .5f;
        d.pitch = -.25f * (1 - ease(.5f, 1.2f, t));
        d.squash = .16f * pulse(.45f, .6f, .7f, 1.1f, t) + .05f * ease(2.4f, 3.6f, t);
        float w = (1 - ease(.5f, 1.4f, t));
        d.wl = d.wr = .9f * w + .10f;
        d.hp = mixf(-.28f, .30f, ease(3.4f, 4.8f, t));
        d.hy = .25f - .1f * sinf(t);
        d.hOff = V(0, mixf(.04f, -.12f, ease(3.4f, 4.8f, t)), 0);
        d.mood = -1;
        d.ly = .4f;
        d.blink = blinkAt(t, .4f);
        emitDuck(F, M.C.grey, d);
        float k = t / 6;
        f3 lead = mixv(V(-4.0f, 6.0f, -20), V(13, 13.6f, -82), k);
        for (auto& a : fl) emitSwan(F, M.C.swan, flying(lead + mv(mRy(PI / 2 + .95f), a.p * 1.2f), PI / 2 + .95f, t, a.ph, 1.10f));
        leafRain(F, 40, t, V(0, 2.4f, 1), V(6, 3, 4), .09f, .15f);
    };
}

// ---------- 冬 ----------
static f2 gHole = {0, 8};
static float gHoleR = 1.7f;

static Part iceSheet(f2 cam, float hole) {
    gHoleR = hole;
    Hf h = [](float x, float z) {
        float d = simd_length(f2{x, z} - gHole) + .5f * (noise(V(x * 1.2f, 3, z * 1.2f)) - .5f);
        return d < gHoleR ? -.6f : .035f;
    };
    Part P = terrain(h,
                     [](float x, float z) {
                         float n = fbm(V(x * .35f, 2, z * .35f));
                         float ck = fabsf(noise(V(x * .55f, 11, z * .55f)) - .5f);
                         f3 c = cmix(hex(0x9CC4E4), hex(0xDDEBF8), sstep(.35f, .62f, n));
                         c = cmix(c, hex(0xF6F8FF), sstep(.60f, .70f, noise(V(x * .8f, 17, z * .8f))));
                         return cmix(c, hex(0x6FA2D0), .55f * (1 - sstep(.0f, .022f, ck)));
                     },
                     cam, 40, 110000, .55f, 77, .25f, {B_FLAT, B_STREAK});
    for (auto& s : P.s) s.flags |= F_GLOSS;
    return P;
}

static void winterPond(Stage& S, const Light& L, f2 hole, float hr) {
    gShore = 0;
    gHole = hole;
    S.sky(L);
    S.ground(pondH);
    S.makeTrees();
    S.ridges();
    S.E.place(S.E.add(iceSheet(S.cam, hr)), mI());
    S.reedRing(46, [](float x, float z) { return z < 6; });
    S.grassField(pondH, nestClear, 700, 30, .45f, 2);
    needAir(S.E, 0);
}

static void snowfall(Frame& F, int n, float t, f3 c, f3 half, float s0 = .030f, float s1 = .085f, float wind = .5f) {
    static std::vector<int> one;
    one = {PR.snow};
    Rng r(9);
    for (int i = 0; i < n; i++) {
        f3 b = V(r.r(-1, 1), r.r(-1, 1), r.r(-1, 1)) * half;
        float ph = r.f() * 6.28f, sp = r.r(.6f, 1.3f);
        f3 p = b + V(wind * t * sp, -1.05f * t * sp, .1f * t) + V(sinf(t * .9f + ph), 0, cosf(t * .7f + ph)) * .30f;
        for (int k = 0; k < 3; k++) p[k] = wrapf(p[k], -half[k], half[k]);
        face(F, PR.snow, c + p, r.r(s0, s1), V(1.05f), sat((half.y - fabsf(p.y)) / (half.y * .15f)) * .95f);
    }
}

static void s20(Film& M) {
    Stage S(M.E, WINTER, f2{0, 17});
    Light L = lWinter();
    L.sunCol = V(.95f, .72f, .72f);
    winterPond(S, L, f2{0, 8.6f}, 2.1f);
    S.treeLine(pondH, 46, 2, 26, [&](float x, float z) { return z < 6 && !(z > -4 && fabsf(x) < 18); });
    S.treeAt(pondH, -17, 3, 1.35f, 0);
    S.treeAt(pondH, 17.5f, 0, 1.25f, 1);
    S.water(V(1, 0, 0), 30000, .26f);
    M.needGrey();
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .02f;
        F.eye = V(-1.0f + t * .10f, 2.9f, 18.2f - t * .30f) + hand(t, .015f);
        F.look = V(0, 1.6f, 2);
        F.fov = 38;
        F.paint = .02f + t / 1.45f;
        if (F.paint > 1.72f) F.paint = 9;
        F.paintC = {0, 8};
        F.paintR = 26;
        DuckPose d;
        d.pos = V(.15f, .02f * sinf(t * 1.4f), 8.7f);
        d.yaw = .5f;
        d.swim = true;
        d.s = 1.25f;
        d.hp = .22f;
        d.hOff = V(0, -.10f, 0);
        d.mood = -.8f;
        d.blink = std::max(.3f, blinkAt(t, .3f));
        emitDuck(F, M.C.grey, d);
        wake(F, [](float) { return f2{.15f, 8.7f}; }, t, .06f, 3, 1.0f, .4f);
        snowfall(F, 520, t, V(0, 3.5f, 9), V(11, 4.6f, 7), .035f, .10f);
    };
}

static int snowCap(Engine& E, uint64_t seed) {
    Part P;
    solid(
        P, [](f3 p) { return std::max(sdEll(p, V(.30f, .17f, .30f)) + .06f * (noise(p * 7) - .5f), -p.y - .02f); }, V(-.45f, -.15f, -.45f),
        V(.45f, .35f, .45f), .035f, [](f3, f3 n) { return cmix(hex(0xC9D2F0), hex(0xFFFFFF), sat(n.y)); }, hex(0x9AA6D8), 900, .12f, .06f,
        [](f3 p, f3) { return V(-p.z, 0, p.x); }, {B_BLOB, B_DAB}, F_FUR, seed, .02f, .05f);
    return E.add(P);
}

static void s21(Film& M) {
    Stage S(M.E, WINTER, f2{0, 9});
    Light L = lWinter();
    L.sunCol = V(.70f, .62f, .80f);
    L.expo = .95f;
    winterPond(S, L, f2{0, -40}, .1f);
    S.treeLine(pondH, 40, 2, 24, [&](float x, float z) { return z < 0; });
    S.reed(-2.2f, 4.2f, .8f);
    S.reed(2.6f, 3.8f, .85f);
    M.needGrey();
    int cap = snowCap(M.E, 61);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.eye = V(.75f - t * .05f, 1.05f, 11.6f - t * .20f) + hand(t, .008f);
        F.look = V(0, .68f, 6);
        F.fov = 27;
        float sh = .010f * sinf(t * 38) * (.5f + .5f * sinf(t * 2.1f));
        DuckPose d;
        d.pos = V(sh, .04f, 6);
        d.yaw = -.10f;
        d.sit = true;
        d.hp = .30f;
        d.hOff = V(0, -.20f, -.02f);
        d.squash = .08f;
        d.mood = -1;
        d.blink = std::max(blinkAt(t, .2f, 2.0f), .52f + .48f * ease(3.0f, 4.0f, t));
        d.ly = -.4f;
        d.breath = sinf(t * 3) * .8f;
        f3 hc = emitDuck(F, M.C.grey, d);
        F.add(cap, mT(hc + V(.0f, .335f, -.03f)) * mRy(.4f) * mRx(.22f) * mS(.95f));
        F.add(cap, mT(V(sh, .78f, 5.50f)) * mRy(2) * mRx(-.2f) * mS(V(1.0f, .8f, .9f)));
        snowfall(F, 420, t, V(0, 2, 7), V(5, 2.6f, 4), .018f, .045f, .9f);
    };
}

static void girlSet(Film& M, Stage& S, const Light& L) {
    winterPond(S, L, f2{0, -40}, .1f);
    S.treeLine(pondH, 44, 2, 24, [&](float x, float z) { return z < 0; });
    S.reed(-4.2f, 3.2f, .9f);
    S.reed(-5.4f, 2.6f, .95f);
    S.reed(5.6f, 1.8f, .9f);
    M.needGrey();
    M.needGirl();
}

static const f3 GP = V(-.55f, .04f, 6.2f);

static std::vector<f3> ringPts(f3 c, float yaw, float R) {
    std::vector<f3> q;
    m4 m = mT(c) * mRy(yaw);
    for (int i = 0; i <= 18; i++) {
        float a = (i / 18.f - .5f) * 2 * PI + PI;
        q.push_back(mp(m, V(sinf(a) * R, .02f * cosf(a * 2), cosf(a) * R)));
    }
    return q;
}

static void s22(Film& M) {
    Stage S(M.E, WINTER, f2{0, 11});
    Light L = lWinter();
    girlSet(M, S, L);
    int cap = snowCap(M.E, 61);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.eye = V(-2.1f + t * .05f, 2.35f - t * .03f, 16.2f - t * .32f) + hand(t, .012f);
        F.look = V(.55f, mixf(2.0f, 1.55f, ease(1.8f, 3.4f, t)), 5.6f);
        F.fov = 33;
        float wk = std::min(t, 2.3f);
        GirlPose g;
        float in = easeOut(0, 2.3f, t);
        g.s = .80f;
        g.pos = mixv(V(5.2f, .03f, 1.6f), V(1.15f, .03f, 5.0f), in);
        g.yaw = mixf(-.95f, -.62f, ease(1.6f, 2.6f, t));
        g.walk = wk * 6.5f;
        g.walkAmp = 1 - ease(1.8f, 2.3f, t);
        g.kneel = ease(2.2f, 3.2f, t);
        g.lean = .05f + .22f * ease(2.4f, 3.4f, t);
        g.hp = .06f - .12f * g.kneel;
        g.ly = -.15f;
        g.lx = -.3f;
        g.hy = -.12f;
        g.mood = .78f;
        g.blink = blinkAt(t, .3f);
        float off = ease(3.2f, 4.1f, t), wr = ease(4.4f, 5.7f, t);
        g.scarf = t < 3.3f;
        f3 hl = V(.62f, 2.75f, .55f), hr = V(-.62f, 2.75f, .55f);
        m4 gi = simd_inverse(mT(g.pos) * mRy(g.yaw) * mS(g.s));
        f3 nk = GP + V(0, .80f, .06f);
        f3 wl = mixv(nk + V(.72f, .85f, -.25f), nk + V(.42f, .06f, -.12f), wr),
           wrr = mixv(nk + V(-.42f, .85f, -.75f), nk + V(-.32f, .10f, -.42f), wr);
        f3 rest = V(.75f, 1.5f, .70f), rest2 = V(-.75f, 1.5f, .70f);
        float a = ease(2.6f, 3.2f, t);
        g.handL = mixv(mixv(rest, hl, a), mp(gi, wl), off);
        g.handR = mixv(mixv(rest2, hr, a), mp(gi, wrr), off);
        emitGirl(F, M.C.girl, g);
        m4 gm = mT(g.pos) * mRy(g.yaw) * mS(g.s);
        f3 A = mp(gm, g.handL), B = mp(gm, g.handR);
        DuckPose d;
        float sh = .008f * sinf(t * 38) * (1 - wr);
        d.pos = GP + V(sh, 0, 0);
        d.yaw = .25f;
        d.sit = true;
        float lk = ease(3.4f, 4.6f, t);
        d.hp = mixf(.30f, -.16f, lk);
        d.hOff = V(0, mixf(-.18f, .02f, lk), 0);
        d.hy = .55f * lk;
        d.mood = mixf(-1, .35f, ease(4.6f, 6, t));
        d.blink = std::max(mixf(1, 0, ease(3.2f, 3.8f, t)), blinkAt(t, .7f));
        d.ly = .5f * lk;
        f3 hc = emitDuck(F, M.C.grey, d);
        float cp = 1 - ease(4.2f, 4.7f, t);
        if (cp > .02f)
            F.add(cap, mT(hc + V(.0f, .335f - .5f * (1 - cp), -.03f - .5f * (1 - cp))) * mRx(.22f - 1.5f * (1 - cp)) * mS(.95f * cp));
        if (t >= 3.3f) {
            f3 rc = hc + V(-.02f, -.42f, -.03f);
            auto R = ringPts(rc, .25f, .43f);
            std::vector<f3> q;
            for (int i = 0; i <= 18; i++) {
                float u = i / 18.f;
                f3 h = mixv(A, B, u) + V(0, -.55f * sinf(u * PI) * (1 - .6f * wr), .10f * sinf(u * PI));
                q.push_back(mixv(h, R[i], wr));
            }
            emitScarf(F, M.C.girl.scarf, q, .115f, 1.1f);
            if (wr > .6f) scarfOn(F, M.C.girl.scarf, rc, .25f, .43f, .118f * ease(.6f, 1, wr), t, ease(.6f, 1, wr));
        }
        snowfall(F, 380, t, V(0, 3, 8), V(8, 3.6f, 6), .022f, .06f, .4f);
    };
}

static void s23(Film& M) {
    Stage S(M.E, WINTER, f2{0, 11});
    Light L = lWinter();
    L.sunDir = V(-.60f, .30f, .45f);
    L.sunCol = V(1.45f, 1.02f, .72f);
    girlSet(M, S, L);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.eye = V(-.95f + t * .05f, 1.75f, 13.0f - t * .14f) + hand(t, .010f);
        F.look = V(.24f, 1.62f, 5.8f);
        F.fov = 28;
        GirlPose g;
        g.s = .80f;
        g.kneel = 1;
        g.pos = V(1.05f, .03f, 5.1f);
        g.yaw = -.42f;
        g.lean = .26f;
        g.hp = .16f + .03f * sinf(t * 1.6f);
        g.hy = -.22f;
        g.hr = .10f;
        g.mood = .72f;
        g.blink = blinkAt(t, .3f, 2.6f);
        g.scarf = false;
        g.lx = -.3f;
        g.ly = -.3f;
        m4 gi = simd_inverse(mT(g.pos) * mRy(g.yaw) * mS(g.s));
        float pat = .05f * sinf(t * 4.2f) * pulse(.6f, 1.2f, 3.6f, 4.2f, t);
        DuckPose d;
        d.pos = GP;
        d.yaw = .22f;
        d.sit = true;
        d.hp = -.10f;
        d.hy = .42f;
        d.hr = .12f;
        d.mood = .55f;
        d.ly = .45f;
        d.lx = .3f;
        d.blink = std::max(blinkAt(t, .8f), pulse(3.6f, 3.9f, 4.6f, 4.9f, t));
        f3 hc = emitDuck(F, M.C.grey, d);
        g.handR = mp(gi, hc + V(.10f, .52f + pat, -.16f));
        g.handL = V(.45f, 1.75f, .95f);
        emitGirl(F, M.C.girl, g);
        scarfOn(F, M.C.girl.scarf, hc + V(-.02f, -.42f, -.03f), .22f, .43f, .118f, t);
        snowfall(F, 300, t, V(0, 2.4f, 8), V(6, 3, 5), .018f, .045f, .3f);
        motes(F, 40, t, V(0, 1.6f, 7), V(4, 1.4f, 3), .045f, V(1.0f, .62f, .30f), 21);
    };
}

// 梦：漩涡星空
static Part swirlSky(uint64_t seed) {
    Part P;
    P.proxy = P.under = false;
    Rng r(seed);
    float R = 410;

    struct C {
        f3 d;
        float s, w;
    };

    std::vector<C> cs;
    for (int i = 0; i < 15; i++)
        cs.push_back({norm(V(r.r(-1, 1), r.r(.05f, .75f), r.r(-1, -.1f))), r.f() < .5f ? 1.f : -1.f, r.r(.14f, .30f)});
    f3 deep = hex(0x14235E), mid = hex(0x2F5FB0), lt = hex(0x8FC0EE), gold = hex(0xFFE59A);
    for (int i = 0; i < 62000; i++) {
        float y = r.r(-.45f, 1);
        f3 d = norm(V(r.g(), 0, r.g())) * sqrtf(1 - y * y) + V(0, y, 0);
        f3 t = simd_cross(d, V(0, 1, 0));
        f3 c = cmix(mid, deep, sstep(-.1f, .7f, y + .3f * (noise(d * 5) - .5f)));
        for (auto& k : cs) {
            float a = acosf(std::clamp(simd_dot(d, k.d), -1.f, 1.f));
            float w = expf(-a * a / (k.w * k.w));
            f3 tg = simd_cross(k.d, d) * k.s + (k.d - d) * .12f;
            t = t * (1 - w) + norm(tg + V(1e-4f)) * w * 1.6f;
            float band = .5f + .5f * sinf(a * 62 + r.g() * .5f);
            c = cmix(c, lt, w * band * .62f);
            c = cmix(c, gold, sat(1 - a / (k.w * .30f)) * .95f);
        }
        c = cmix(c, lt, .35f * sstep(.62f, .74f, noise(d * 3.4f + V(9))));
        GStroke s = mk(d * R, d * -1.f, t, jitter(c, r, .035f, .10f), r.r(16, 30), r.r(3.6f, 7.0f), r.f() < .55f ? B_STREAK : B_FLAT,
                       F_NOLIGHT | F_TWOSIDED, r.f());
        s.bend = r.g() * .06f;
        P.s.push_back(s);
    }
    for (int i = 0; i < 260; i++) {
        float y = r.r(-.2f, .95f);
        f3 d = norm(V(r.g(), 0, r.g())) * sqrtf(1 - y * y) + V(0, y, 0);
        GStroke s =
            mk(d * (R - 6), d * -1.f, V(0, 1, 0), hex(0xFFF2C4), r.r(3, 8), r.r(3, 8), B_SPARK, F_GLOW | F_NOLIGHT | F_TWOSIDED, r.f());
        P.s.push_back(s);
    }
    return P;
}

static void s24(Film& M) {
    gShore = 2;
    Engine& E = M.E;
    Stage S(E, WINTER, f2{0, 0});
    Light L = lNight();
    L.sunDir = V(-.35f, .42f, .55f);
    L.sunCol = V(1.0f, .98f, 1.05f);
    L.top = V(.10f, .16f, .42f);
    L.mid = V(.16f, .26f, .56f);
    L.hor = V(.30f, .40f, .66f);
    L.ground = V(.24f, .26f, .46f);
    L.fog = V(.20f, .32f, .62f);
    L.fogD = .004f;
    L.expo = 1.15f;
    needAir(E, 0);
    int sk = E.add(swirlSky(77));
    E.place(sk, mI(), V(1), false);
    E.place(E.add(disc(V(.42f, .26f, -.87f), 396, 40, hex(0xFFF9E2), hex(0xF2DD9C), V(.36f, .36f, .38f), 3.0f, 9)), mI(), V(1), false);
    int pf[3];
    for (int i = 0; i < 3; i++) pf[i] = E.add(puff(920 + i, hex(0xC9D8FF), hex(0x5468B8)));
    M.needGrey();
    M.needGirl();
    M.needSwans(false, true);
    auto fl = vee(6, 3.1f);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.eye = V(1.6f - t * .28f, .9f + .10f * t, 9.4f - t * .14f) + hand(t, .05f);
        F.look = V(.35f, 1.0f + .10f * t, 0);
        F.fov = 33;
        float fp = sinf(t * 8.5f);
        DuckPose d;
        d.pos = V(-.1f + .25f * sinf(t * .7f), .35f + .22f * sinf(t * 1.3f) + .10f * fp, .6f);
        d.yaw = PI / 2 - .55f;
        d.legs = false;
        d.pitch = -.12f + .06f * sinf(t * 1.3f);
        d.roll = .10f * sinf(t * .9f);
        d.wl = d.wr = 1.0f + .12f * fp;
        d.wf = .42f * fp;
        d.hp = -.10f;
        d.hy = -.18f;
        d.mood = .85f;
        d.blink = std::max(blinkAt(t, .4f), pulse(5.6f, 6.0f, 7.2f, 7.6f, t));
        d.s = 1.05f;
        f3 hc = emitDuck(F, M.C.grey, d);
        scarfOn(F, M.C.girl.scarf, hc + V(-.06f, -.40f, -.02f), d.yaw, .40f, .112f, t * 2, .0f);
        {
            std::vector<f3> u;
            for (int i = 0; i <= 10; i++) {
                float k = i / 10.f;
                u.push_back(
                    hc + V(-.40f - 1.35f * k, -.40f + .10f * k + .13f * sinf(k * 6 - t * 7) * k, -.10f + .10f * sinf(k * 5 - t * 6) * k));
            }
            emitScarf(F, M.C.girl.scarf, u, .105f, .45f);
        }
        for (int i = 0; i < 6; i++) {
            f3 o = fl[i].p;
            (void)o;
            const f3 at[6] = {V(-5.2f, 3.4f, -5),  V(4.6f, 3.9f, -8.5f), V(-10.5f, 5.6f, -12),
                              V(-1.2f, 6.2f, -13), V(7.4f, .6f, -7.5f),  V(-9.0f, .4f, -7)};
            SwanPose w = flying(at[i] + V(t * .22f, .25f * sinf(t * .8f + i), 0), PI / 2 - .25f, t * .72f, fl[i].ph, 1.0f);
            w.tint = V(.66f, .82f, 1.12f);
            w.alpha = .86f;
            w.mood = .4f;
            w.hy = -.3f;
            emitSwan(F, M.C.swan, w);
        }
        Rng r(6);
        for (int i = 0; i < 46; i++) {
            float z = r.r(-46, 5), x = wrapf(r.r(-50, 50) - t * mixf(3.2f, 1.6f, sat(-z / 40)), -50, 50);
            F.add(pf[i % 3], mT(V(x, -3.4f - r.f() * 1.4f, z)) * mRy(r.f() * .8f) * mS(V(2.8f, 1.7f, 2.0f) * r.r(.7f, 1.5f)), V(1), 1,
                  {0, 0, 0, 0}, 0, false);
        }
        Rng q(8);
        for (int i = 0; i < 110; i++) {
            f3 p = V(wrapf(q.r(-9, 9) - t * 2.6f, -9, 9), q.r(-2.4f, 5), q.r(-6, 4));
            face(F, PR.spark, p, q.r(.05f, .16f) * (.5f + .5f * sinf(t * 5 + i)), V(1.0f, .92f, .62f));
        }
    };
}

// ---------- 春 ----------
static void s25(Film& M) {
    gShore = 2;
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, 1});
    Light L = lSpring(V(-.55f, .52f, -.45f));
    needAir(E, 0);
    S.sky(L);
    PalSet p = S.pal;
    auto snow = [](float x, float z) {
        float d = simd_length(f2{x + .05f, z - .2f});
        return sstep(.40f, .56f, noise(V(x * .75f, 4, z * .75f)) + .30f * expf(-d * d * .55f) - .02f * std::max(0.f, d - 4));
    };
    auto pud = [](float x, float z) {
        return simd_length(f2{(x - 1.5f) * .75f, z - 1.6f}) + .35f * (noise(V(x * 2, 6, z * 2)) - .5f);
    };
    Hf h = [=](float x, float z) {
        return .16f * snow(x, z) + .10f * noise(V(x * 2, 1, z * 2)) * snow(x, z) - .16f * (1 - sstep(.55f, .95f, pud(x, z))) + .02f;
    };
    E.place(E.add(terrain(
                h,
                [=](float x, float z) {
                    f3 g = cmix(p.g1, p.g2, noise(V(x, 1, z)));
                    f3 e = cmix(hex(0x8A6A4A), g, sstep(.35f, .6f, noise(V(x * 2, 8, z * 2))));
                    return cmix(e, cmix(hex(0xF8F9FF), hex(0xC2CEF2), .5f * noise(V(x * 1.4f, 3, z * 1.4f))), snow(x, z));
                },
                S.cam, 90, 190000, .30f, 9)),
            mI());
    S.makeTrees();
    S.ridges(7);
    for (int i = 0; i < 14; i++) {
        float a = -1.2f + i * .18f, R = 15 + S.r.f() * 12;
        S.treeAt([](float, float) { return 0.f; }, sinf(a) * R, 1 - cosf(a) * R, S.r.r(.8f, 1.2f));
    }
    S.lanes = {{f2{0, .2f}, f2{.2f, 6}, 1.5f, 1.2f}};
    S.grassField(h, [=](float x, float z) { return snow(x, z) > .25f || pud(x, z) < 1.1f ? 0.f : .8f; }, 2600, 20, .36f, .3f);
    S.water(V(1, 0, 0), 26000, .13f);
    int stem, bloom, leafP, clod;
    {
        Part P;
        P.under = P.proxy = false;
        Rng r(3);
        for (int i = 0; i < 9; i++) {
            GStroke s = mk(V(0, (i + .5f) / 9, 0), V(0, 0, 1), V(0, 1, 0), jitter(hex(0x6FB548), r, .05f, .05f), .20f, .060f, B_FLAT,
                           F_TWOSIDED, r.f());
            P.s.push_back(s);
        }
        stem = E.add(P);
    }
    {
        Part P;
        P.under = P.proxy = false;
        Rng r(4);
        for (int k = 0; k < 9; k++) {
            float a = k * 2 * PI / 9;
            f3 d = V(cosf(a), sinf(a), 0);
            for (int j = 0; j < 3; j++) {
                GStroke s = mk(d * (.21f - j * .02f) + V(0, 0, .02f + j * .012f), norm(V(d.x * -.35f, d.y * -.35f, 1)), d,
                               cmix(j == 0   ? hex(0xF58FB4)
                                    : j == 1 ? hex(0xFFC2D8)
                                             : hex(0xFFE9F0),
                                    hex(0xFFFFFF), r.f() * .25f),
                               .36f - j * .08f, .17f - j * .045f, B_PETAL, F_LEAF, r.f());
                s.bias = .02f + j * .02f;
                P.s.push_back(s);
            }
        }
        for (int i = 0; i < 60; i++) {
            float a = r.f() * 6.28f, q = sqrtf(r.f()) * .085f;
            GStroke s = mk(V(cosf(a) * q, sinf(a) * q, .07f), V(0, 0, 1), V(cosf(a), sinf(a), 0),
                           jitter(cmix(hex(0xFFC22E), hex(0xF58A1E), q / .085f), r, .06f, .08f), .035f, .022f, B_DAB, F_TWOSIDED, r.f());
            s.bias = .10f;
            P.s.push_back(s);
        }
        bloom = E.add(P);
    }
    {
        Part P;
        P.under = P.proxy = false;
        Rng r(5);
        for (int i = 0; i < 3; i++) {
            GStroke s = mk(V(.22f, .06f, 0), V(0, 1, .3f), norm(V(1, .45f, 0)), jitter(hex(0x7CC24E), r, .06f, .06f), .46f, .15f - i * .04f,
                           B_LEAF, F_LEAF, r.f());
            s.bias = .02f * i;
            s.bend = .10f;
            P.s.push_back(s);
        }
        leafP = E.add(P);
    }
    clod = snowCap(E, 62);
    int ice;
    {
        Part P;
        solid(
            P,
            [](f3 p) {
                float u = sat(-p.y / .9f);
                return (simd_length(f2{p.x, p.z}) - mixf(.085f, .008f, u)) * .8f + std::max(0.f, fabsf(p.y + .45f) - .45f);
            },
            V(-.2f, -1, -.2f), V(.2f, .1f, .2f), .022f, [](f3 p, f3) { return cmix(hex(0xBFE0F6), hex(0xFFFFFF), noise(p * 9)); },
            hex(0x7AA8D8), 900, .16f, .03f, [](f3, f3) { return V(0, -1, 0); }, {B_STREAK, B_FLAT}, F_GLOSS, 63);
        ice = E.add(P);
    }
    int twig;
    {
        Part P;
        Rng r(6);
        solid(
            P, [](f3 p) { return sdCap(p, V(-2.6f, .5f, 0), V(1.3f, -.12f, .1f), .10f, .035f); }, V(-2.8f, -.5f, -.3f), V(1.5f, .8f, .4f),
            .05f, [](f3 p, f3 n) { return n.y > .45f ? hex(0xF6F8FF) : cmix(hex(0x6A4A48), hex(0xA08070), noise(p * 6)); }, hex(0x3A2838),
            2600, .20f, .05f, [](f3, f3) { return V(1, -.16f, 0); }, {B_FLAT, B_STREAK}, 0, 64);
        for (int i = 0; i < 90; i++) {
            float u = r.r(.2f, 1);
            f3 c = mixv(V(-2.6f, .5f, 0), V(1.3f, -.12f, .1f), u) + V(r.g() * .05f, .07f + r.f() * .09f, r.g() * .06f);
            GStroke s = mk(c, V(r.g(), .5f, 1), V(r.g(), r.g(), 0), jitter(r.f() < .5f ? hex(0xFFB7CE) : hex(0xFFE3EC), r, .04f, .06f),
                           .12f, .085f, B_PETAL, F_LEAF, r.f());
            s.wind = .02f;
            s.bias = .03f;
            P.s.push_back(s);
        }
        twig = E.add(P);
    }
    M.anim = [=](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .02f;
        F.wind = .5f;
        F.eye = V(.75f - t * .05f, 1.42f, 6.0f - t * .11f) + hand(t, .006f);
        F.look = V(.36f, .74f, .3f);
        F.fov = 30;
        F.paint = .02f + t / 1.3f;
        if (F.paint > 1.72f) F.paint = 9;
        F.paintC = {0, 1};
        F.paintR = 14;
        F.add(twig, mT(V(1.05f, 1.62f, 1.1f)) * mRz(.012f * sinf(t * 1.3f)));
        float ix[3] = {.55f, 1.25f, 1.85f}, il[3] = {.38f, .55f, .30f};
        for (int i = 0; i < 3; i++) F.add(ice, mT(V(ix[i], 1.62f - .15f * (ix[i] - 1.05f) + .04f, 1.13f)) * mS(V(.9f, il[i], .9f)));
        for (int k = 0; k < 9; k++) {
            float T0 = .75f + k * .82f, u = t - T0;
            f3 tip = V(1.25f, 1.06f, 1.13f);
            if (u > -.35f && u < 0) face(F, PR.drop, tip, .035f * (1 + u / .35f), V(1.15f));
            if (u >= 0 && u < .45f) face(F, PR.drop, V(tip.x, tip.y - 5.0f * u * u, tip.z), .038f, V(1.15f));
            if (u >= .45f && u < 3)
                for (int j = 0; j < 2; j++) {
                    float a = u - .45f - j * .18f;
                    if (a > 0) F.rings.push_back({tip.x, tip.z, a * .55f, .22f * expf(-a * 1.6f)});
                }
        }
        float g = ease(3.9f, 6.2f, t), op = backOut(5.8f, 7.2f, t) * (t > 5.8f);
        float hh = .02f + .80f * g;
        f3 b = V(-.05f, h(-.05f, .25f) - .04f, .25f);
        float sw = .05f * sinf(t * 1.6f) * g;
        F.add(stem, mT(b) * mRz(-sw) * mS(V(1, hh, 1)));
        f3 top = b + V(sw * hh, hh, 0);
        for (int e = -1; e <= 1; e += 2)
            F.add(leafP, mT(b + V(0, hh * .30f, 0)) * mRy(e > 0 ? .3f : PI - .3f) * mRz(.5f - .4f * g) * mS(.75f * g + .01f));
        F.add(bloom, mT(top) * mRz(sw * 2) * mRx(-.22f + .5f * (1 - op)) *
                         mS(V(mixf(.28f, .82f, op), mixf(.40f, .82f, op), .9f) * std::max(.05f, ease(3.9f, 4.9f, t))));
        float c = ease(5.0f, 5.8f, t);
        F.add(clod, mT(b + V(.02f + .55f * c, .10f + hh * .98f * (1 - c) + .04f * (1 - c), .05f + .12f * c)) * mRz(-1.0f * c) *
                        mS(V(.62f, .55f, .62f)));
        motes(F, 50, t, V(0, 1, 1), V(3, 1, 3), .035f, V(1.0f, .80f, .55f), 22);
    };
}

static void springPond(Stage& S, const Light& L, int trees, std::function<bool(float, float)> ok) {
    gShore = 0;
    needAir(S.E, 0);
    S.sky(L);
    S.ground(pondH);
    S.makeTrees();
    S.ridges();
    S.treeLine(pondH, trees, 3, 26, ok);
    S.grassField(pondH, nestClear, 2800, 34, .5f, 1.6f);
}

static bool farSide(float x, float z) {
    return z < 6 && !(z > -4 && fabsf(x) < 20);
}

static void petals(Frame& F, int n, float t, f3 c, f3 half, float s0 = .055f, float s1 = .10f) {
    drift(F, {PR.petal}, n, t, c, half, V(.55f, -.42f, .12f), .35f, s0, s1, 2.0f, 41);
}

static void s26(Film& M) {
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, 9});
    Light L = lSpring(V(.45f, .42f, -.70f));
    springPond(S, L, 46, farSide);
    S.reedRing(36, [](float x, float z) { return z < 2; });
    S.lilies(20, [](float x, float z) { return z < 1; });
    S.water(V(1, 0, 0));
    M.needSwans(true, false);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        float ps = ease(2.8f, 5.0f, t);
        F.eye = V(1.5f - t * .06f, 2.55f + .2f * ps, 9.7f + 1.9f * ps) + hand(t, .010f);
        F.look = V(.05f, 1.15f + .35f * ps, 5.0f);
        F.fov = 36;
        SwanPose w = calm(V(0, 0, 5.2f), PI - .12f, t, 0, 1.25f);
        float a = pulse(.7f, 1.2f, 1.6f, 2.3f, t) * (.05f + .018f * sinf(t * 16)) + ease(2.7f, 4.9f, t);
        w.open = a;
        w.flap = .42f * a + (.10f * sinf(t * 2.4f) + .30f * sinf(t * 7) * pulse(5.2f, 5.6f, 6.4f, 7.0f, t)) * a;
        w.flap2 = .16f * a + .12f * sinf(t * 2.4f - .9f) * a;
        float sd = ease(1.0f, 1.8f, t) - 2 * ease(4.2f, 5.0f, t) * 0;
        w.head = V(.62f * sd, 1.12f, 1.35f);
        w.n1 = V(.1f, .75f, .60f);
        w.n2 = V(.05f, .50f, .05f);
        w.hy = 1.7f * sd;
        w.hp = .1f;
        w.mood = .2f;
        emitSwan(F, M.C.hero, w);
        petals(F, 50, t * (t > 4.4f ? 1.2f : 1.f), V(0, 1.8f, 6), V(5, 2.4f, 4), .05f, .09f);
        wake(F, [](float) { return f2{0, 5.2f}; }, t, .12f, 4, .7f, .9f);
        motes(F, 40, t, V(0, 1.4f, 5), V(4, 1.4f, 3), .04f, V(1.0f, .80f, .55f), 22);
    };
}

// 踏水起飞：从左侧助跑，拍着翅膀离开水面，迎着光往右上方去
static void s27(Film& M) {
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, 9});
    Light L = lSpring(V(.66f, .36f, .42f));
    L.sunCol = V(1.62f, 1.24f, .92f);
    springPond(S, L, 46, farSide);
    S.reedRing(40, [](float x, float z) { return z < 4; });
    S.lilies(18, [](float x, float z) { return z < -3; });
    S.water(V(1, 0, 0));
    M.needSwans(true, false);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.wind = .5f + pulse(.4f, 1.0f, 3, 4, t);
        F.windF = 3;
        auto at = [](float t) {
            float run = t * 1.05f + .22f * t * t, up = ease(1.5f, 5.4f, t);
            return V(-4.3f + run, 4.9f * powf(up, 1.25f), 3.2f + .22f * run);
        };
        f3 P = at(t);
        float up = ease(1.5f, 5.4f, t), a = t * 6.6f - 1.2f, o = ease(-.6f, .5f, t);
        F.eye = V(.6f + .25f * t, 1.25f, 13.4f) + hand(t, .016f);
        F.look = V(P.x * .62f + .7f, 1.55f + P.y * .94f, 3.6f);
        F.fov = 40 + 6 * ease(2.0f, 4.6f, t);
        SwanPose w;
        w.pos = P + V(0, -.10f * sinf(a) * o, 0);
        w.yaw = PI / 2 - .34f;
        w.roll = .10f * up;
        w.s = 1.15f;
        w.rise = .90f * ease(-.1f, 1.0f, t);
        w.legs = 1;
        w.run = 2 * PI * (t - .15f) / .72f;
        w.runAmp = 1 - ease(2.0f, 2.8f, t);
        w.tuck = ease(2.3f, 3.7f, t);
        w.pitch = -.22f * pulse(.1f, .9f, 2.6f, 4.4f, t);
        w.open = o;
        w.flap = .20f + .62f * sinf(a) * o;
        w.flap2 = -.05f + .50f * sinf(a - 1.1f) * o;
        float str = ease(.4f, 3.0f, t);
        w.head = V(0, 1.85f - 1.0f * str, 1.7f + .95f * str);
        w.n1 = V(0, .5f, .8f);
        w.n2 = V(0, .3f, -.6f);
        w.mood = .5f;
        w.blink = blinkAt(t, .3f, 3.4f);
        emitSwan(F, M.C.hero, w);
        for (int k = 0; k < 6; k++) {
            float T0 = .15f + k * .36f, u = t - T0;
            if (u > 0) {
                f3 q = at(T0);
                F.rings.push_back({q.x + .47f, q.z + .17f + (k % 2 ? -.3f : .3f), .3f + u * 1.6f, .34f * expf(-u * .8f)});
            }
        }
        Rng r(12);
        for (int i = 0; i < 420; i++) {
            int st = i % 6;
            float T0 = .15f + st * .36f + r.f() * .06f, u = t - T0, /* 每一脚踩下去溅起一簇水花 */ a2 = r.f() * 6.28f, sp = r.r(.5f, 1.9f),
                  vy = r.r(1.6f, 3.9f), sz = r.r(.025f, .075f);
            if (u < 0 || u > 1.4f) continue;
            f3 q = at(T0) + V(.42f, 0, .17f + (st % 2 ? -.3f : .3f));
            f3 p =
                V(q.x - .7f * u + cosf(a2) * (.14f + sp * .8f * u), .05f + vy * u - 4.6f * u * u, q.z + sinf(a2) * (.14f + sp * .8f * u));
            if (p.y > 0) face(F, PR.drop, p, sz, V(1.35f, 1.3f, 1.2f));
        }
        petals(F, 90, t * 1.5f, V(0, 2.5f, 6), V(6, 3, 4));
    };
}

static void s28(Film& M) {
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, 26});
    Light L = lSpring(V(-.50f, .46f, -.55f));
    L.fogD = .0055f;
    gShore = 4;
    needAir(E, 0);
    S.sky(L);
    S.ground(pondH, false, 260000);
    S.makeTrees(70000);
    S.ridges(10);
    S.treeLine(pondH, 110, 2.4f, 40, [](float x, float z) { return !(fabsf(x) < 10 && z > 9) && z < 60; });
    S.flowerField(pondH, 2600, 30, [](float, float) { return 1; });
    S.grassField(pondH, [](float, float) { return .8f; }, 1500, 34, .6f, 0);
    S.lilies(40, [](float, float) { return true; });
    S.water(V(1, 0, 0), 60000, .7f);
    M.needSwans(true, false);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        float u = t / 7;
        f3 p = V(1.2f * sinf(u * 4), mixf(8.6f, 6.4f, u), mixf(56, 24, u));
        float a = t * 4.6f;
        F.eye = p + V(.9f - .15f * t, 2.35f - .06f * sinf(a), 4.7f);
        F.look = p + V(.0f, -1.35f, -7.0f);
        F.up = norm(V(.10f * cosf(u * 4), 1, 0));
        F.fov = 54;
        SwanPose w = flying(p, PI, t, 0, 1.0f);
        w.flap = .10f + .34f * sinf(a);
        w.flap2 = -.04f + .34f * sinf(a - 1.15f);
        w.roll = -.08f * cosf(u * 4);
        w.head = V(0, .30f, 2.9f);
        emitSwan(F, M.C.hero, w);
        petals(F, 60, t, p + V(0, 0, -4), V(6, 4, 5), .07f, .13f);
    };
}

static void swanLake(Film& M, Stage& S, const Light& L, int trees = 46) {
    springPond(S, L, trees, farSide);
    S.treeAt(pondH, -18, 2, 1.3f, 0);
    S.treeAt(pondH, 18.5f, -3, 1.2f, 1);
    S.reedRing(40, [](float x, float z) { return z < 4; });
    S.lilies(34, [](float x, float z) { return z < -3 || fabsf(x) > 8; });
    S.water(V(1, 0, 0));
    M.needSwans(true, true);
}

static void s29(Film& M) {
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, 14});
    Light L = lSpring();
    swanLake(M, S, L);
    for (auto p : {f2{-3.1f, 13.3f}, f2{-4.0f, 13.6f}, f2{3.4f, 13.2f}, f2{4.4f, 13.5f}}) S.reed(p.x, p.y, 1.0f);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .03f;
        float dn = ease(3.9f, 6.3f, t);
        F.eye = V(.2f + t * .04f, 2.35f - .35f * dn, 15.2f) + hand(t, .012f);
        F.look = mixv(V(.1f, 1.5f, 0), V(.1f, -1.0f, 9.6f), dn);
        F.fov = 36;
        f3 ps[5] = {V(-3.6f, 0, 3.4f), V(-.6f, 0, 1.4f), V(2.6f, 0, 3.0f), V(5.2f, 0, .2f), V(-6.2f, 0, -.6f)};
        for (int i = 0; i < 5; i++) {
            float dir = i % 2 ? -1.f : 1.f;
            f3 p = ps[i] + V(dir * t * .32f, 0, 0);
            SwanPose w = calm(p, dir * PI / 2 - dir * .30f, t, i * 1.7f, 1.2f);
            if (i == 1) {
                w.head = V(0, 1.5f, 1.65f);
                w.hp = .3f;
            }
            w.open = i == 2 ? .10f : 0;
            emitSwan(F, M.C.swan, w);
            if (i < 4) wake(F, [=](float tk) { return f2{ps[i].x + dir * tk * .32f, ps[i].z}; }, t, .10f, 3, .8f, .7f);
        }
        petals(F, 110, t, V(0, 3, 8), V(9, 3.6f, 7));
    };
}

// ---------- 倒影 ----------
static const f3 HP = V(0, 0, -.2f); // 主角停在岸边浅水

static SwanPose heroBow(float t, float up, float s) {
    SwanPose w = calm(HP, PI, t, .3f, s);
    f3 lo = V(0, .98f, 1.72f), hi = V(0, 2.12f, 1.28f);
    w.head = mixv(lo, hi, up);
    w.n1 = mixv(V(0, 1.15f, .55f), V(0, .75f, .95f), up);
    w.n2 = mixv(V(0, .62f, -.10f), V(0, .85f, -.35f), up);
    w.hp = mixf(.62f, .04f, up);
    w.ly = mixf(-.5f, .1f, up);
    return w;
}

static void s30(Film& M) {
    gShore = 1;
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, -1});
    Light L = lSpring(V(.45f, .46f, -.62f));
    L.waterF = .74f;
    L.expo = .94f;
    L.deep = V(.13f, .22f, .36f);
    needAir(E, 0);
    S.sky(L);
    S.ground(pondH);
    S.makeTrees();
    S.ridges(7);
    S.treeLine(pondH, 30, 9, 34, [](float x, float z) {
        return !(fabsf(x) < 6 && z > 0); /* 主角头后面不放树 */
    });
    S.grassField(pondH, [](float x, float z) { return fabsf(x) < 1.8f && z < 2.4f ? .1f : .95f; }, 3000, 22, .5f, .2f);
    S.flowerField(pondH, 900, 13, [](float x, float z) { return fabsf(x) < 1.6f ? 0.f : 1; });
    for (auto p : {f2{-3.4f, .1f}, f2{-4.3f, .3f}, f2{3.6f, .2f}, f2{4.6f, 0}, f2{5.8f, .3f}, f2{-5.7f, .2f}})
        S.reed(p.x, p.y, S.r.r(.75f, 1.05f));
    S.lilies(14, [](float x, float z) { return z < -1.5f && fabsf(x) > 3.2f && z > -7; });
    S.water(V(1, 0, 0), 60000, .26f);
    M.needSwans(true, false);
    M.needGrey();
    // 0-5 秒水波晃动看不清；5-9 秒倒影里的灰笔触一片片飘散；9 秒后镜头抬起看见真正的他
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        float calmK = ease(1.5f, 5.0f, t), mo = ease(5.6f, 9.6f, t), up = ease(9.2f, 11.6f, t);
        F.waterAmp = mixf(.055f, .012f, calmK);
        F.waterDistort = mixf(.13f, .045f, calmK);
        F.eye = V(.40f - t * .02f, mixf(1.75f, 1.60f, up), mixf(-6.2f, -8.8f, up)) + hand(t, .006f);
        F.look = mixv(V(0, -1.75f, -1.4f), V(0, 1.42f, -.4f), up);
        F.fov = mixf(30, 36, up);
        SwanPose w = heroBow(t, .92f * ease(10.2f, 12.0f, t), 1.25f);
        w.yaw = PI + .50f;
        w.mood = mixf(-.35f, .5f, ease(10.5f, 12.0f, t));
        w.blink = std::max(blinkAt(t, .4f), pulse(10.0f, 10.15f, 10.2f, 10.4f, t));
        w.hy = .12f * sinf(t * .8f) * (1 - up) - .22f;
        float o = ease(12.0f, 13.8f, t);
        w.open = .85f * o;
        w.flap = .55f * o + .08f * sinf(t * 2.2f) * o;
        w.flap2 = .10f * o;
        w.fl = 0;
        SwanPose real = w;
        real.fl = mo < 1 ? F_NOREF : 0;
        emitSwan(F, M.C.hero, real);
        if (mo < 1) {
            SwanPose rf = w;
            rf.fl = F_ONLYREF;
            rf.alpha = ease(.10f, .45f, mo);
            if (rf.alpha > .01f) emitSwan(F, M.C.hero, rf);
            DuckPose g;
            g.fl = F_ONLYREF;
            g.pos = V(-.35f, -.02f, -1.35f);
            g.yaw = PI + .30f;
            g.swim = true;
            g.s = 1.55f;
            g.hp = .50f;
            g.hOff = V(0, -.14f, .14f);
            g.pitch = .10f;
            g.mood = -.8f;
            g.ly = -.4f;
            g.blink = blinkAt(t, .4f);
            g.morph = mo;
            emitDuck(F, M.C.grey, g);
        }
        for (int i = 0; i < 6; i++) {
            float u = t - (i - 1) * .85f;
            if (i < 5 && u > 0) F.rings.push_back({.3f * sinf(i * 2.f), -2.7f + .3f * cosf(i * 3.f), u * .95f, .34f * expf(-u * .75f)});
        }
        if (mo > 0 && t < 13) {
            Rng r(17);
            for (int i = 0; i < 90; i++) {
                float T0 = 5.8f + r.f() * 3.4f, u = t - T0;
                f3 b = V(r.r(-.7f, .7f), .02f, r.r(-3.2f, -1.6f));
                float a = r.f() * 6.28f, sp = r.r(.5f, 1.1f);
                if (u < 0 || u > 3.2f) continue;
                f3 p = b + V(.55f * u * sp + .2f * sinf(u * 3 + a), .62f * u * sp, .15f * cosf(u * 2 + a));
                F.add(PR.petal, mT(p) * mRy(a + u * 2) * mRx(a + u * 1.6f) * mS(.10f),
                      mixv(V(.52f, .62f, .66f), V(1.02f, 1.3f, 1.12f), sat(u / 2.2f)), 1 - ease(2.4f, 3.2f, u), {0, 0, 0, 0}, 0, false);
            }
        }
        petals(F, 60, t, V(0, 2.4f, 0), V(6, 3, 4));
        motes(F, 50, t, V(0, 1.4f, 0), V(5, 1.6f, 3), .045f, V(1.0f, .80f, .55f) * ease(8, 11, t), 23);
    };
}

static void s32a(Film& M) {
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, 9});
    Light L = lSpring(V(-.70f, .42f, .10f));
    L.expo = .92f;
    swanLake(M, S, L);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .025f;
        F.eye = V(-2.1f + t * .08f, 2.0f, 13.2f - t * .12f) + hand(t, .008f);
        F.look = V(.35f, 2.05f, 6.4f);
        F.fov = 27;
        SwanPose w = calm(V(0, 0, 6.2f), .55f, t, .2f, 1.25f);
        float c = pulse(.35f, .55f, 1.0f, 1.35f, t);
        w.beak = 3.4f * c;
        w.hp = -.22f * pulse(.1f, .5f, 1.1f, 1.8f, t);
        w.head = V(0, 2.12f + .12f * c, 1.30f + .06f * c);
        w.mood = .30f;
        w.hy = -.25f + .45f * ease(1.9f, 3.0f, t);
        w.mood = .30f + .55f * c;
        w.blink = std::max(w.blink, c);
        emitSwan(F, M.C.hero, w);
        for (int i = 0; i < 3; i++) {
            float u = t - .5f - i * .22f;
            if (u > 0) F.rings.push_back({.4f, 7.2f, .3f + u * 1.5f, .26f * expf(-u * .8f)});
        }
        petals(F, 60, t, V(0, 2.4f, 7), V(5, 3, 4));
    };
}

static void s32b(Film& M) {
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, 14});
    Light L = lSpring();
    swanLake(M, S, L);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .03f;
        F.eye = V(1.5f - t * .16f, 5.0f + t * .14f, 18.6f - t * .22f) + hand(t, .015f);
        F.look = V(.1f, 1.15f, 4.4f);
        F.fov = 36;
        SwanPose h = calm(V(0, 0, 5.0f), .25f, t, .2f, 1.25f);
        h.mood = .5f;
        h.hy = .5f * sinf(t * .8f);
        emitSwan(F, M.C.hero, h);
        float in = ease(.6f, 6.6f, t);
        for (int i = 0; i < 6; i++) {
            float a = -2.35f + i * .94f + (i > 2 ? .0f : 0);
            a = (i - 2.5f) * .86f + PI;
            f3 e = V(sinf(a) * 4.7f, 0, 5.0f + cosf(a) * 3.9f), s0 = V(sinf(a) * 11, 0, 5.0f + cosf(a) * 10);
            f3 p = mixv(s0, e, in);
            f3 d = V(0, 0, 5.0f) - p;
            SwanPose w = calm(p, atan2f(d.x, d.z), t, i * 1.3f, 1.2f);
            float b = std::max(pulse(.05f, .2f, .6f, .9f, t - i * .05f), pulse(1.05f, 1.2f, 1.7f, 2.0f, t - i * .05f));
            w.beak = 3.2f * b;
            w.hp = -.12f * b + .16f * ease(4.6f, 6.2f, t);
            w.mood = .45f;
            w.open = .12f * pulse(1, 2, 4, 5, t) * (i % 2);
            emitSwan(F, M.C.swan, w);
            if (i % 2 == 0)
                wake(
                    F,
                    [=](float tk) {
                        f3 q = mixv(s0, e, ease(.6f, 6.6f, tk));
                        return f2{q.x, q.z};
                    },
                    t, .14f, 4, .7f, .8f);
        }
        petals(F, 130, t, V(0, 3, 9), V(9, 3.6f, 7));
    };
}

// ---------- 重逢 ----------
static void s33(Film& M) {
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, 18});
    Light L = lSpring(V(-.55f, .44f, .45f));
    S.lanes = {{f2{0, 15.8f}, f2{.8f, 21.8f}, 2.4f, 1.4f}};
    springPond(S, L, 40, farSide);
    needEggs(E);
    float y = pondH(NP.x, NP.z);
    E.place(PR.nest, mT(V(NP.x, y - .02f, NP.z)));
    for (auto p : {f2{-2.5f, 14.5f}, f2{-3.3f, 14.9f}, f2{-2.9f, 13.9f}, f2{2.6f, 14.2f}, f2{3.4f, 14.6f}, f2{3.0f, 13.6f},
                   f2{-4.2f, 14.4f}, f2{4.4f, 14.0f}, f2{-5.2f, 13.6f}, f2{5.6f, 13.4f}})
        S.reed(p.x, p.y, S.r.r(.8f, 1.05f));
    S.flowerField(pondH, 700, 9, [](float x, float z) { return simd_length(f2{x, z - 15.6f}) > 2.4f ? 1.f : 0.f; });
    S.water(V(1, 0, 0));
    M.needMom();
    M.needKids(3);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        float psh = ease(2.6f, 7.0f, t);
        F.eye = mixv(V(1.5f, y + 1.7f, 22.0f), V(.80f, y + 1.75f, 20.9f), psh) + hand(t, .008f);
        F.look = V(.05f, y + mixf(1.20f, 1.56f, psh), 15.6f);
        F.fov = 33;
        float up = backOut(3.0f, 3.8f, t) * (t > 3.0f);
        DuckPose p;
        p.pos = V(-.05f, y + .28f, 15.4f);
        p.yaw = .30f;
        p.sit = true;
        p.hp = mixf(.42f, -.10f, up);
        p.hy = mixf(-.35f, .45f, up) - .35f * ease(4.8f, 5.8f, t);
        p.hOff = V(0, mixf(-.22f, .10f, up), 0);
        p.blink = std::max(blinkAt(t, .6f) * (t > 4), 1 - ease(2.9f, 3.3f, t));
        p.mood = mixf(.4f, -.10f, up) + .75f * ease(6.0f, 7.2f, t);
        p.ly = .2f * up;
        p.wl = p.wr = .12f * pulse(3.0f, 3.3f, 3.7f, 4.3f, t) + .10f * ease(6, 7, t);
        p.breath = sinf(t * 1.8f);
        emitDuck(F, M.C.mom, p);
        for (int i = 0; i < 3; i++) {
            DuckPose k;
            k.pos = V(-1.0f + i * .92f + (i == 1 ? .15f : 0), y + .24f, 16.25f + .10f * (i == 1));
            k.s = .72f;
            k.sit = true;
            k.yaw = -.25f + .25f * i;
            float lk = ease(3.5f + i * .2f, 4.1f + i * .2f, t);
            k.hy = mixf(.2f * wob(t, 1.4f, i * 2), .5f - .35f * i, lk);
            k.hp = -.18f * lk;
            k.hr = .15f * wob(t, 1.1f, i);
            k.blink = blinkAt(t, i * .3f, 2.4f);
            k.mood = .3f;
            emitDuck(F, M.C.kids[i], k);
        }
        petals(F, 70, t, V(0, 3, 16), V(5, 3, 4));
        motes(F, 40, t, V(0, 2, 16), V(4, 1.6f, 4), .045f, V(1.0f, .80f, .55f), 24);
    };
}

static void s34(Film& M) {
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, 9});
    Light L = lSpring(V(-.60f, .34f, .30f));
    L.sunCol = V(1.52f, 1.12f, .78f);
    swanLake(M, S, L);
    M.needMom();
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .022f;
        F.eye = V(-.85f + t * .09f, 1.75f, 14.6f - t * .17f) + hand(t, .008f);
        F.look = V(.18f, 1.32f, 6.0f);
        F.fov = 31;
        float in = easeOut(-.8f, 3.4f, t), a = ease(1.5f, 3.8f, t), dn = ease(1.6f, 3.6f, t);
        DuckPose p;
        p.pos = V(mixf(-3.1f, -1.45f, in), .02f * sinf(t * 1.9f), 6.15f);
        p.yaw = .95f;
        p.swim = true;
        p.hug = a;
        p.wl = .05f;
        p.hy = -.52f * a;
        p.hp = .06f + .16f * a;
        p.hr = -.16f * a;
        p.hOff = V(.02f, .05f, .10f) * a;
        p.mood = mixf(.3f, .85f, a);
        p.blink = std::max(blinkAt(t, .4f), ease(4.2f, 5.0f, t));
        p.beak = talk(t, 5.6f, 7.2f) * .35f;
        emitDuck(F, M.C.mom, p);
        SwanPose w = calm(V(1.78f, 0, 5.75f), -1.02f, t, .5f, 1.25f);
        w.head = mixv(V(0, 2.1f, 1.30f), V(.12f, 1.02f, 1.50f), dn);
        w.n1 = mixv(V(0, .75f, .95f), V(0, 1.05f, .60f), dn);
        w.n2 = mixv(V(0, .62f, -.45f), V(0, .34f, -.50f), dn);
        w.hy = .35f + .42f * dn;
        w.hp = .05f - .12f * dn;
        w.hr = -.18f * dn;
        w.mood = mixf(.2f, .85f, dn);
        w.blink = std::max(w.blink, ease(4.5f, 5.3f, t));
        emitSwan(F, M.C.hero, w);
        wake(F, [=](float tk) { return f2{mixf(-3.1f, -1.45f, easeOut(-.8f, 3.4f, tk)), 6.1f}; }, t, .13f, 4, .8f, .8f);
        petals(F, 90, t, V(0, 2.4f, 8), V(5, 3, 4));
        motes(F, 60, t, V(0, 1.6f, 7), V(5, 1.6f, 3), .05f, V(1.0f, .74f, .45f), 25);
    };
}

// ---------- 尾声 ----------
static void s35(Film& M) {
    Engine& E = M.E;
    gShore = 0;
    Stage S(E, SPRING, f2{0, 12});
    Light L = lSunset();
    L.sunDir = V(-.35f, .20f, -.90f);
    L.sky.glowDir = L.sunDir;
    L.top = V(.40f, .40f, .72f);
    L.mid = V(.78f, .60f, .70f);
    L.sunCol = V(1.65f, 1.05f, .66f);
    L.waterF = .78f;
    L.fogD = .0035f;
    L.fog = V(1.0f, .74f, .54f);
    L.expo = 1.14f;
    L.contrast = .50f;
    swanLake(M, S, L);
    M.needGrey();
    M.needMom();
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .014f;
        F.waterDistort = .045f;
        float x = -1.1f + t * .22f;
        F.eye = V(x * .7f + .35f, 1.95f, 16.4f - t * .06f) + hand(t, .008f);
        F.look = V(x * .7f + .15f, -.10f, 5.4f);
        F.fov = 39;
        SwanPose w = calm(V(x, 0, 5.6f), PI / 2 - .45f, t, .4f, 1.2f);
        w.mood = .45f;
        w.hp = .12f + .20f * pulse(2.0f, 3.2f, 5.6f, 6.8f, t);
        w.ly = -.3f;
        w.fl = F_NOREF;
        emitSwan(F, M.C.hero, w);
        DuckPose g;
        g.fl = F_ONLYREF;
        g.pos = V(x + .25f, .02f, 5.9f);
        g.yaw = PI / 2 - .55f;
        g.swim = true;
        g.s = 1.75f;
        g.mood = .75f;
        g.hp = .10f;
        g.hy = -.15f;
        g.hr = .08f * sinf(t * 1.1f);
        g.blink = w.blink;
        g.tint = V(1.30f);
        emitDuck(F, M.C.grey, g);
        petals(F, 60, t, V(0, 2.4f, 8), V(6, 3, 5));
        motes(F, 60, t, V(0, 1.6f, 7), V(6, 1.6f, 4), .05f, V(1.0f, .62f, .32f), 26);
    };
}

static void s36(Film& M) {
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, 14});
    Light L = lSpring();
    swanLake(M, S, L, 50);
    M.needMom();
    M.needKids(3);
    needBug(E, hex(0xFF9E4A), hex(0x7A2E2A));
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .03f;
        float bk = ease(0, 9, t);
        F.eye = V(.2f, 2.6f + .5f * bk, 15.8f + 3.6f * bk) + hand(t, .010f);
        F.look = V(0, mixf(1.4f, .55f, bk), 2);
        F.fov = 38;
        F.paint = t < 4.0f ? 9 : mixf(1.80f, .40f, ease(4.0f, 8.8f, t));
        F.keepCast = t > 3.9f;
        F.paintC = {0, 5.4f};
        F.paintR = 24;
        auto px = [](float u) {
            return -1.6f + u * .20f;
        };
        float x = px(t);
        SwanPose w = calm(V(x + 1.6f, 0, 5.6f), PI / 2 - .5f, t, .2f, 1.25f);
        w.mood = .5f;
        w.hy = -.5f - .5f * pulse(.6f, 1.4f, 3.2f, 4.0f, t);
        emitSwan(F, M.C.hero, w);
        DuckPose p;
        p.pos = V(x - 1.35f, .02f * sinf(t * 2), 6.4f);
        p.yaw = PI / 2 - .4f;
        p.swim = true;
        p.hy = -.2f;
        p.mood = .7f;
        p.blink = blinkAt(t, .6f);
        emitDuck(F, M.C.mom, p);
        for (int i = 0; i < 3; i++) {
            DuckPose k;
            k.pos = V(x - 2.9f - i * .80f, .02f * sinf(t * 2.6f + i), 6.7f);
            k.s = .72f;
            k.swim = true;
            k.yaw = PI / 2 - .3f;
            k.hy = -.3f + .2f * wob(t, 1.2f, i);
            k.mood = .7f;
            k.blink = blinkAt(t, i * .3f);
            emitDuck(F, M.C.kids[i], k);
        }
        wake(F, [=](float tk) { return f2{px(tk) + 1.6f, 5.6f}; }, t, .13f, 4, .9f, .7f);
        f3 ps[3] = {V(-5.6f, 0, 1.2f), V(5.2f, 0, .4f), V(7.8f, 0, 2.6f)};
        for (int i = 0; i < 3; i++) {
            float dir = i ? -1.f : 1.f;
            emitSwan(F, M.C.swan, calm(ps[i] + V(dir * t * .15f, 0, 0), dir * PI / 2, t, i * 1.7f, 1.15f));
        }
        petals(F, 110, t, V(0, 3, 9), V(9, 3.6f, 7));
        butterfly(F, V(-4.6f + t * .30f, 3.1f + .3f * sinf(t * 1.6f), 9.5f), 1.2f, .20f, t);
    };
}

static std::map<std::string, std::function<void(Film&)>> SHOTS = {
    {"s01", s01},   {"s02", s02},   {"s03", s03},   {"s04", s04}, {"s05", s05},   {"s06", s06},   {"s07", s07},   {"s08a", s08a},
    {"s08b", s08b}, {"s09", s09},   {"s10", s10},   {"s11", s11}, {"s12", s12},   {"s13", s13},   {"s14a", s14a}, {"s14b", s14b},
    {"s15", s15},   {"s16", s16},   {"s17", s17},   {"s18", s18}, {"s19a", s19a}, {"s19b", s19b}, {"s20", s20},   {"s21", s21},
    {"s22", s22},   {"s23", s23},   {"s24", s24},   {"s25", s25}, {"s26", s26},   {"s27", s27},   {"s28", s28},   {"s29", s29},
    {"s30", s30},   {"s32a", s32a}, {"s32b", s32b}, {"s33", s33}, {"s34", s34},   {"s35", s35},   {"s36", s36}};
