// 《丑小鸭》镜头表与渲染入口
#include "stage.hpp"
#include <thread>
#include <map>

struct Cast {
    DuckModel grey, mom, hen0, hen1;
    std::vector<DuckModel> kids;
    SwanModel hero, swan;
    GirlModel girl;
    bool has[8] = {};
};

struct Film {
    Engine& E;
    Cast C;
    std::function<void(float, Frame&)> anim;
    float dur = 5;
    bool back = false;

    Film(Engine& e) : E(e) {}

    void needGrey() {
        if (!C.has[0]) {
            C.grey = makeDuck(E, specGrey());
            C.has[0] = true;
        }
    }

    void needKids(int n = 4) {
        while ((int)C.kids.size() < n) C.kids.push_back(makeDuck(E, specYellow(3 + C.kids.size())));
    }

    void needMom() {
        if (!C.has[1]) {
            C.mom = makeDuck(E, specMother());
            C.has[1] = true;
        }
    }

    void needSwans(bool hero = true, bool others = true) {
        if (hero && !C.has[2]) {
            C.hero = makeSwan(E, true);
            C.has[2] = true;
        }
        if (others && !C.has[3]) {
            C.swan = makeSwan(E, false);
            C.has[3] = true;
        }
    }

    void needHens() {
        if (!C.has[4]) {
            C.hen0 = makeDuck(E, specHen(0));
            C.hen1 = makeDuck(E, specHen(1));
            C.has[4] = true;
        }
    }

    void needGirl() {
        if (!C.has[5]) {
            C.girl = makeGirl(E);
            C.has[5] = true;
        }
    }
};

#include "shots.hpp"

static void savePng(const uint8_t* px, int W, int H, const std::string& f) {
    char cmd[900];
    snprintf(cmd, 900, "ffmpeg -v error -y -f rawvideo -pix_fmt rgba -s %dx%d -i - -frames:v 1 -update 1 '%s'", W, H, f.c_str());
    FILE* fp = popen(cmd, "w");
    fwrite(px, 1, size_t(W) * H * 4, fp);
    pclose(fp);
}

int main(int argc, char** argv) {
    // film <源码目录> <镜头> <宽> <高> still <输出前缀> t1 t2 ...   或   film ... movie <输出.mp4> [时长秒]
    std::string dir = argv[1], id = argv[2];
    int W = atoi(argv[3]), H = atoi(argv[4]);
    std::string mode = argv[5], out = argv[6];
    std::string logPrefix = "[renderShot 镜头渲染][镜头=" + id + "]";
    gDir = dir;
    Engine E(W, H, dir);
    Film F(E);
    auto it = SHOTS.find(id);
    if (it == SHOTS.end()) {
        fprintf(stderr, "%s 没有这个镜头\n", logPrefix.c_str());
        return 2;
    }
    if (mode == "movie" && argc > 7) F.dur = atof(argv[7]);
    if (mode == "movie" && argc > 8) {
        std::vector<uint8_t> b(size_t(W) * H * 4);
        FILE* bf = fopen(argv[8], "rb");
        if (!bf || fread(b.data(), 1, b.size(), bf) != b.size()) {
            fprintf(stderr, "%s 上一镜末帧读取失败\n", logPrefix.c_str());
            return 4;
        }
        fclose(bf);
        E.setBack(b.data());
        F.back = true;
    }
    auto now = [] {
        return clock_gettime_nsec_np(CLOCK_MONOTONIC) / 1e9;
    };
    double t0 = now();
    it->second(F);
    E.upload();
    fprintf(stderr, "%s 布景用时 %.1f 秒\n", logPrefix.c_str(), now() - t0);
    auto frame = [&](float t, int k) {
        Frame f;
        f.t = t;
        F.anim(t, f);
        f.hasBack = F.back;
        return E.render(f, k);
    };
    if (mode == "still") {
        for (int i = 7; i < argc; i++) {
            float t = atof(argv[i]);
            double a = now();
            auto px = frame(t, 0);
            fprintf(stderr, "%s t=%.2f 可见 %.2fM 笔，%.0f ms\n", logPrefix.c_str(), t, E.lastVis / 1e6, (now() - a) * 1e3);
            savePng(px, W, H, out + "_" + argv[i] + ".png");
        }
        return 0;
    }
    int n = lroundf(F.dur * 24);
    char cmd[1200];
    snprintf(cmd, 1200,
             "ffmpeg -v error -y -f rawvideo -pix_fmt rgba -s %dx%d -r 24 -i - -c:v libx264 -threads 8 -preset medium -crf 12 -pix_fmt "
             "yuv420p -color_primaries bt709 -color_trc bt709 -colorspace bt709 -vf scale=out_color_matrix=bt709:out_range=tv '%s'",
             W, H, out.c_str());
    FILE* fp = popen(cmd, "w");
    double a = now();
    for (int i = 0; i < n; i++) {
        auto px = frame(i / 24.f, i);
        if (fwrite(px, 1, size_t(W) * H * 4, fp) != size_t(W) * H * 4) {
            fprintf(stderr, "%s 写入失败\n", logPrefix.c_str());
            return 3;
        }
        if (i % 48 == 47) fprintf(stderr, "%s %d/%d 帧，%.2f 秒/帧\n", logPrefix.c_str(), i + 1, n, (now() - a) / (i + 1));
    }
    int rc = pclose(fp);
    fprintf(stderr, "%s 完成 %d 帧，用时 %.0f 秒，编码返回 %d\n", logPrefix.c_str(), n, now() - a, rc);
    return rc != 0;
}
