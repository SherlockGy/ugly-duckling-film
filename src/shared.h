// CPU 与 GPU 共用的数据布局。全部使用 4 字节标量排布，避免两端对齐差异。
#pragma once
#ifdef __METAL_VERSION__
#include <metal_stdlib>
typedef metal::packed_float3 pf3;
typedef metal::packed_float4 pf4;
#else
#include <simd/simd.h>
#include <cstdint>

struct pf3 {
    float x, y, z;

    pf3() : x(0), y(0), z(0) {}

    pf3(simd_float3 v) : x(v.x), y(v.y), z(v.z) {}

    operator simd_float3() const { return simd_make_float3(x, y, z); }
};

struct pf4 {
    float x, y, z, w;

    pf4() : x(0), y(0), z(0), w(0) {}

    pf4(simd_float4 v) : x(v.x), y(v.y), z(v.z), w(v.w) {}
};

typedef uint32_t uint;
#endif

// 笔触标志位
#define F_TWOSIDED 1u    // 两面可见（草、叶、羽毛）
#define F_WATER 2u       // 水面笔触，取倒影颜色
#define F_GLOW 4u        // 发光叠加
#define F_EYE 8u         // 眼睛，程序化绘制
#define F_DECAL 16u      // 按三维朝向铺贴，不朝向镜头展宽
#define F_NOLIGHT 32u    // 不受光（天空）
#define F_FUR 64u        // 绒毛：柔光并带逆光轮廓
#define F_LEAF 128u      // 薄叶：背光透亮
#define F_CLIPY 256u     // 水面以下不画
#define F_FEATHER 512u   // 羽毛：保持三维宽度方向，但不至于完全变线
#define F_NOSHADOW 1024u // 不接收阴影（飘雪、花瓣等）
#define F_GLOSS 2048u    // 有高光（嘴、蛋、丝带）

#define F_ONLYREF 4096u // 实例只出现在水面倒影里
#define F_NOREF 8192u   // 实例不进入倒影

#define F_KEEP 16384u // 画面褪回白纸时仍完整保留（片尾的角色）

// 模型空间里的一笔
struct GStroke {
    pf3 p;
    float len;
    pf3 n;
    float wid;
    pf3 t;
    float seed;
    pf3 c;
    float bias; // bias：排序与深度测试时向镜头方向的偏移
    float bend, wind;
    uint brush, flags;
};

// 场景里的一个实例
struct GInst {
    pf4 m0, m1, m2, m3; // 列主序仿射矩阵
    pf4 tint;           // rgb 乘色，w 不透明度
    pf4 prm;            // 眼睛：眨眼、视线x、视线y、情绪；其他：x=蜕变进度
    pf4 avg;            // 平均反照率，用于一次反弹光；w=出现时间偏移
    uint part, flags;
    float scale, phase;
};

struct GChunk {
    uint inst, start, count, pad;
};

// 屏幕上待画的一笔
struct VStroke {
    pf3 a;
    float wid;
    pf3 b;
    float seed;
    pf3 c;
    float reveal;
    pf3 side;
    float bias;
    pf3 col;
    float alpha;
    pf4 extra;
    uint brush, flags;
    float depth, fog;
};

struct GRing {
    float x, z, r, amp;
};

struct GUni {
    pf4 eye, right, up, fwd;            // 相机；fwd.w = 焦距（像素）
    pf4 res;                            // 宽、高、近平面、时间
    pf4 sunDir, sunCol;                 // sunDir.w 光源张角；sunCol.w 逆光轮廓强度
    pf4 skyTop, skyMid, skyHor, ground; // 环境光颜色
    pf4 fogCol, fogPrm;                 // fogPrm: 密度、起始距离、最大值、阳光雾色混合
    pf4 waterDeep, waterPrm;            // waterPrm: 反射下限、扭曲强度、波浪幅度、是否有水
    pf4 wind;                           // 方向 xz、强度、频率
    pf4 paint;                          // 落笔进度、中心 x、z、半径；进度>=9 表示全部画完
    pf4 post;                           // 暗角、纸纹、厚涂、泛光
    pf4 grade;                          // 曝光、饱和、暖度、对比
    pf4 misc;                           // 环境光倍率、环境光线数、阴影光线数、是否倒影通道
    pf4 morphA;                         // 蜕变：中心 xyz、备用
    uint nRing, frame, hasBack, flags;
    GRing ring[24];
};
