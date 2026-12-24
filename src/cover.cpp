// 发布封面：与影片共用同一套角色、光照和笔触渲染器，每个比例单独布景、摆姿势、定机位（不是从影片里截图裁切）
// 用法与 film.cpp 相同：cover <源码目录> <封面名> <宽> <高> still <输出前缀> <时刻>
#include "film.cpp"

// 封面专用片名：与片头同一份字形，但笔触更宽、顺着笔画轮廓走，边缘干净，不起毛
static std::vector<int> coverTitleParts(Engine& E) {
    std::vector<int> r;
    static float D[3][120][120];
    FILE* f = fopen((gDir + "/title.bin").c_str(), "rb");
    if (!f || fread(D, 4, 3 * 120 * 120, f) != 3 * 120 * 120) {
        fprintf(stderr, "[coverTitleParts 封面片名] 字形文件读取失败\n");
        exit(5);
    }
    fclose(f);
    for (int k = 0; k < 6; k++) {
        auto* d = &D[k % 3];
        bool bk = k > 2, ya = k % 3 == 2;
        float gr = bk ? (ya ? .058f : .068f) : (ya ? .010f : .020f);
        auto fld = [=](float px, float py) {
            float x = std::clamp((px + .5f) * 119, 0.f, 118.f), y = std::clamp((.5f - py) * 119, 0.f, 118.f);
            int i = int(x), j = int(y);
            float u = x - i, v = y - j;
            return mixf(mixf((*d)[j][i], (*d)[j][i + 1], u), mixf((*d)[j + 1][i], (*d)[j + 1][i + 1], u), v);
        };
        Sdf sd = [=](f3 p) {
            f2 q = {fld(p.x, p.y) - gr + .018f, fabsf(p.z) - .055f + .018f};
            return std::min(std::max(q.x, q.y), 0.f) + simd_length(simd_max(q, f2{0, 0})) - .018f;
        };
        Fn3 col = [=](f3 p, f3 n) {
            if (bk) return hex(0x1F5A6A);
            f3 c = cmix(hex(0xFFF3D2), hex(0xFFB92E), sstep(.24f, -.40f, p.y));
            return cmix(c, hex(0xE8862A), .75f * (1 - sstep(.25f, .75f, n.z)));
        }; // 正面奶白到金黄，侧棱偏橙，立体感更清楚
        Fn3 flow = [=](f3 p, f3 n) {
            float e = .012f;
            f2 g = {fld(p.x + e, p.y) - fld(p.x - e, p.y), fld(p.x, p.y + e) - fld(p.x, p.y - e)};
            return V(-g.y, g.x, 0) + V(1e-5f, 0, 0);
        };
        Part P;
        P.m = meshSdf(sd, V(-.52f, -.52f, -.11f), V(.52f, .52f, .11f), .0075f, [=](f3 p, f3 n) { return col(p, n) * (bk ? .8f : .95f); });
        Brushing S;
        S.seed = 851 + k;
        S.flags = bk ? 0 : F_GLOSS;
        S.flow = flow;
        S.br = {B_FLAT, B_CHUNK};
        S.lift = 0;
        S.ang = .05f;
        S.clump = .05f;
        S.val = bk ? .008f : .025f;
        S.hue = bk ? .01f : .05f;
        S.color = col;
        S.n = bk ? 30000 : (ya ? 26000 : 20000);
        S.len = bk ? .040f : ya ? .026f : .036f;
        S.wid = bk ? .024f : ya ? .011f : .015f;
        paint(P, P.m, S);
        if (!bk) {
            S.n = ya ? 3600 : 3000;
            S.len = ya ? .034f : .050f;
            S.wid = ya ? .006f : .008f;
            S.bias = .01f;
            S.seed += 9;
            S.mask = [](f3, f3 n) {
                return sat(n.z * 2 - 1);
            };
            S.color = [=](f3 p, f3 n) {
                return cmix(col(p, n), hex(0xFFFDF2), .45f);
            };
            paint(P, P.m, S);
        }
        r.push_back(E.add(P));
    }
    return r;
}

// 片名放在相机坐标里：x、y 为画面坐标（-1～1，右、上为正），h 为单字高占画面高的比例，gap 为字距（以字高计），d 为离相机的距离（决定与角色的前后遮挡）
static void coverTitle(Frame& F, const Engine& E, const std::vector<int>& T, float x, float y, float h, float gap, float d,
                       f3 face = V(1.0f, .94f, .80f), f3 edge = V(.10f, .15f, .24f), float arc = .10f) {
    f3 fw = norm(F.look - F.eye), rt = norm(simd_cross(fw, F.up)), up = simd_cross(rt, fw);
    float th = tanf(F.fov * PI / 360), tw = th * E.W / E.H, s = h * 2 * th * d;
    for (int k = 0; k < 3; k++) {
        float o = (k - 1) * gap * s;
        f3 p = F.eye + fw * d + rt * (x * tw * d + o) + up * (y * th * d - arc * s * fabsf(k - 1.f));
        m4 m = mLook(p, -fw, up) * mRz(-.09f * (k - 1)) * mRy(-.08f * (k - 1)) * mS(s * (k == 1 ? 1.06f : 1.f));
        F.add(T[k], m, face, 1, {0, 0, 0, 0}, F_NOREF, false);
        F.add(T[k + 3], m * mT(V(0, -.012f, -.15f)) * mS(V(1, 1, .5f)), edge, 1, {0, 0, 0, 0}, F_NOREF,
              false); // 背后深色底层比正面宽一圈，当作描边
    }
}

static void openWater(Stage& S, const Light& L, int trees) {
    springPond(S, L, trees, farSide);
    S.treeAt(pondH, -13, -4, 1.25f, 0);
    S.treeAt(pondH, 13.5f, -5, 1.2f, 1);
    S.reedRing(40, [](float x, float z) { return z < 4; });
    S.lilies(34, [](float x, float z) { return z < -3 || fabsf(x) > 8; });
    S.water(V(1, 0, 0));
}

// 小红书 3:4：小灰大头照。围上红围巾，和满屏绿色拉开；脸占画面一半，片名压在头顶上方
static void coverXhs(Film& M) {
    Engine& E = M.E;
    Stage S(E, SUMMER, f2{0, 18});
    Light L = lSummer(V(-.50f, .46f, .60f));
    S.lanes = {{f2{0, 17.6f}, f2{-.4f, 21.6f}, 1.25f, .75f}};
    summerPond(S, L, 44, 3000);
    for (auto p : {f2{-2.6f, 14.8f}, f2{-3.3f, 15.2f}, f2{2.7f, 14.6f}, f2{3.4f, 15.0f}, f2{-1.9f, 14.0f}, f2{2.0f, 13.9f}})
        S.reed(p.x, p.y, 1.0f);
    S.reedRing(26, [](float x, float z) { return z < 4; });
    S.flowerField(pondH, 1500, 7, [](float x, float z) { return simd_length(f2{x, z - 17.4f}) > .95f ? 1.f : 0.f; });
    S.lilies(40, [](float x, float z) { return z > -9; });
    S.water(V(1, 0, 0));
    needAir(E, 0);
    needBug(E, hex(0xFF9E4A), hex(0x7A2E2A));
    M.needGrey();
    M.needGirl();
    auto T = coverTitleParts(E);
    float y = pondH(0, 17.4f);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.eye = V(-.62f, y + 1.50f, 22.6f);
        F.look = V(.02f, y + 1.27f, 17.4f);
        F.fov = 32;
        DuckPose d;
        d.pos = V(0, y - .06f, 17.4f);
        d.s = 1.05f;
        d.tint = V(.74f, .74f, .80f);
        d.yaw = -.02f;
        d.hy = .30f;
        d.hp = .02f;
        d.hr = .13f;
        d.lx = -.30f;
        d.ly = .10f;
        d.mood = .30f;
        d.wl = d.wr = .10f;
        f3 hc = emitDuck(F, M.C.grey, d);
        scarfOn(F, M.C.girl.scarf, hc + V(-.02f, -.46f, -.02f), .02f, .435f, .105f, t);
        butterfly(F, hc + V(.70f, .20f, .35f), -.7f, .17f, .06f);
        motes(F, 50, 3, V(0, y + 1.3f, 17.5f), V(2.2f, 1.3f, 3), .045f, V(.9f, .75f, .4f), 9);
        coverTitle(F, E, T, 0, .735f, .222f, 1.02f, 5.0f);
    };
}

// 抖音竖版：天鹅在上，水里的倒影还是小灰。tall 为 9:16，要紧的内容都收在中间的 3:4 里；否则为 3:4 单独构图
static void coverMirror(Film& M, bool tall) {
    Engine& E = M.E;
    Stage S(E, SPRING, f2{0, 12});
    Light L = lSunset();
    L.sunDir = V(-.62f, .30f, .62f);
    L.sky.glowDir = V(-.35f, .20f, -.90f);
    L.top = V(.44f, .44f, .78f);
    L.mid = V(.80f, .64f, .74f);
    L.sunCol = V(1.32f, .92f, .66f);
    L.waterF = .80f;
    L.fogD = .0035f;
    L.fog = V(1.0f, .76f, .62f);
    L.expo = .96f;
    L.contrast = .46f;
    openWater(S, L, 14);
    M.needSwans(true, false);
    M.needGrey();
    auto T = coverTitleParts(E);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.water = true;
        F.waterAmp = .010f;
        F.waterDistort = .030f;
        F.eye = V(-.1f, 2.0f, 16.6f);
        F.look = tall ? V(-.1f, 1.10f, 5.6f) : V(-.1f, 1.02f, 5.6f);
        F.fov = tall ? 54 : 45;
        SwanPose w = calm(V(-.35f, 0, 5.6f), PI / 2 - .62f, t, .4f, 1.25f);
        w.mood = .45f;
        w.blink = 0;
        w.hp = .16f;
        w.hy = -.30f;
        w.ly = -.35f;
        w.fl = F_NOREF;
        emitSwan(F, M.C.hero, w);
        DuckPose g;
        g.fl = F_ONLYREF;
        g.pos = V(.05f, .02f, 5.9f);
        g.yaw = PI / 2 - .80f;
        g.swim = true;
        g.s = 1.95f;
        g.mood = .55f;
        g.hp = .34f;
        g.hy = -.46f;
        g.tint = V(.86f, .88f, .98f);
        emitDuck(F, M.C.grey, g);
        petals(F, 70, 2.3f, V(0, 2.6f, 8), V(4, 3, 4));
        motes(F, 60, 3, V(0, 1.6f, 7), V(4, 1.6f, 4), .05f, V(1.0f, .66f, .36f), 26);
        if (tall)
            coverTitle(F, E, T, 0, .598f, .148f, 1.06f, 9.0f);
        else
            coverTitle(F, E, T, 0, .77f, .205f, 1.04f, 11.6f);
    };
}

static void coverDyTall(Film& M) {
    coverMirror(M, true);
}

static void coverDy34(Film& M) {
    coverMirror(M, false);
}

// 4:3：四只小黄鸭歪头看着中间“不一样”的小灰
static void cover43(Film& M) {
    Stage S(M.E, SUMMER, f2{0, 18});
    Light L = lSummer(V(-.45f, .45f, .62f));
    S.lanes = {{f2{0, 17.f}, f2{.3f, 21.8f}, 3.0f, 1.6f}};
    nestSet(M, S, L);
    M.needKids(4);
    M.needGrey();
    auto T = coverTitleParts(M.E);
    float y = pondH(0, 17.2f);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.rim = .5f;
        F.water = true;
        F.eye = V(.0f, y + 1.45f, 22.6f);
        F.look = V(0, y + 1.27f, 17.4f);
        F.fov = 31.5f;
        const float X[4] = {-1.54f, -.94f, .96f, 1.56f}, Z[4] = {17.0f, 18.0f, 18.0f, 17.0f};
        for (int i = 0; i < 4; i++) {
            DuckPose d;
            float sd = i < 2 ? 1.f : -1.f;
            d.pos = V(X[i], y, Z[i]);
            d.s = .82f;
            d.yaw = sd * .45f;
            d.hy = sd * (i % 3 ? .20f : .42f);
            d.hr = sd * (i % 2 ? .20f : -.26f);
            d.hp = -.02f;
            d.lx = sd * .55f;
            d.mood = .12f;
            d.beak = i == 1 || i == 3 ? .55f : 0;
            emitDuck(F, M.C.kids[i], d);
        }
        DuckPose g;
        g.pos = V(.0f, y, 17.35f);
        g.s = 1.02f;
        g.tint = V(.76f, .76f, .82f);
        g.yaw = .05f;
        g.hy = .28f;
        g.hp = .04f;
        g.hr = .10f;
        g.lx = -.26f;
        g.ly = .12f;
        g.mood = -.12f;
        emitDuck(F, M.C.grey, g);
        motes(F, 50, 3, V(0, y + 1, 17), V(4, 1.5f, 4), .040f, V(.9f, .75f, .4f), 9);
        coverTitle(F, M.E, T, 0, .715f, .265f, 1.10f, 5.6f);
    };
}

// 哔哩哔哩 16:9：黄昏里小灰在左下仰望天鹅群从右上飞过，片名在右侧中部；左下、右下角留给播放量和时长
static void cover169(Film& M) {
    Engine& E = M.E;
    Stage S(E, AUTUMN, f2{0, 4});
    Light L = lSunset();
    L.sunDir = V(.58f, .28f, .50f);
    L.sky.glowDir = V(.45f, .12f, -.85f);
    S.lanes = {{f2{-1.6f, 0}, f2{-1.2f, 8}, 1.5f, 1.2f}};
    meadowA(M, S, L);
    auto flat = [](float, float) {
        return 0.f;
    };
    for (int i = 0; i < 13; i++) S.treeAt(flat, -30 + i * 5.2f + S.r.g(), -30 - S.r.f() * 14, S.r.r(.75f, 1.0f));
    S.treeAt(flat, -9.5f, -9.0f, 1.05f, 0);
    S.grassField([](float x, float z) { return .12f * noise(V(x * .4f, 2, z * .4f)); }, [](float, float) { return 1; }, 3400, 24, .5f, 0);
    M.needGrey();
    M.needSwans(false, true);
    auto T = coverTitleParts(E);
    E.place(E.add(disc(V(.42f, .13f, -.90f), 398, 30, hex(0xFFF2C8), hex(0xFFB860), V(.55f, .30f, .16f), 3.0f, 12)), mI(), V(1), false);
    M.anim = [=, &M](float t, Frame& F) {
        apply(F, L);
        F.eye = V(.2f, 1.62f, 7.6f);
        F.look = V(.2f, 1.86f, 0);
        F.fov = 40;
        DuckPose d;
        d.pos = V(-1.75f, .05f, 2.6f);
        d.s = 1.25f;
        d.tint = V(.86f, .88f, .98f);
        d.yaw = PI / 2 - .85f;
        d.hy = -.20f;
        d.hp = .10f;
        d.hr = -.10f;
        d.ly = .45f;
        d.lx = .25f;
        d.mood = .15f;
        d.wl = d.wr = .55f;
        emitDuck(F, M.C.grey, d);
        const f3 at[5] = {V(8.6f, 7.9f, -14), V(3.0f, 6.9f, -15), V(3.4f, 9.7f, -19), V(-2.6f, 7.9f, -18), V(-3.6f, 11.3f, -24)};
        for (int i = 0; i < 5; i++) emitSwan(F, M.C.swan, flying(at[i], PI / 2 - .25f, t + i * .37f, 0, 1.05f));
        leafRain(F, 40, t + 2.1f, V(0, 2.4f, -3), V(7, 3, 4), .07f, .12f);
        coverTitle(F, E, T, .345f, .0f, .355f, 1.0f, 6.4f, V(.88f, .92f, 1.12f), V(.10f, .10f, .24f));
    };
}

static const bool coverReg = [] {
    SHOTS["cover_xhs"] = coverXhs;
    SHOTS["cover_dy916"] = coverDyTall;
    SHOTS["cover_dy34"] = coverDy34;
    SHOTS["cover_43"] = cover43;
    SHOTS["cover_169"] = cover169;
    return true;
}();
