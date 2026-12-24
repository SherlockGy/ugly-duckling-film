// Metal 引擎：上传笔触与网格、构建加速结构、逐帧打光排序绘制。
#pragma once
#define NS_PRIVATE_IMPLEMENTATION
#define MTL_PRIVATE_IMPLEMENTATION
#include <Foundation/Foundation.hpp>
#include <Metal/Metal.hpp>
#include "geom.hpp"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>

struct Inst {
    m4 M = matrix_identity_float4x4;
    int part = 0;
    f3 tint = V(1);
    float alpha = 1;
    f4 prm = {0, 0, 0, 0};
    uint flags = 0;
    bool shadow = true, under = true;
};

// 一帧的全部状态
struct Frame {
    f3 eye = V(0, 1, 5), look = V(0, 1, 0), up = V(0, 1, 0);
    float fov = 35;
    float t = 0;
    f3 sunDir = V(.4f, .7f, .5f), sunCol = V(1);
    float sunSize = .05f, rim = .5f, ambK = 1;
    f3 skyTop = V(.3f, .5f, .9f), skyMid = V(.6f, .7f, .9f), skyHor = V(.9f, .9f, .8f), ground = V(.2f, .25f, .12f);
    f3 fogCol = V(.8f, .85f, .85f);
    float fogD = .01f, fogS = 8, fogMax = .9f, fogSun = .3f;
    f3 waterDeep = V(.10f, .22f, .14f);
    float waterF = .35f, waterDistort = .05f, waterAmp = .05f;
    bool water = false;
    f2 windDir = {1, .3f};
    float wind = .5f, windF = 1.4f;
    float paint = 9;
    f2 paintC = {0, 0};
    float paintR = 10;
    float vig = .55f, paper = .22f, impasto = .75f, bloom = .5f, expo = 1, satu = 1.05f, warm = 0, contrast = .15f;
    int ambRays = 14, sunRays = 8;
    bool hasBack = false;
    bool keepCast = false;
    std::vector<GRing> rings;
    std::vector<Inst> dyn;

    void add(int part, const m4& M, f3 tint = V(1), float alpha = 1, f4 prm = {0, 0, 0, 0}, uint flags = 0, bool shadow = true) {
        Inst i;
        i.part = part;
        i.M = M;
        i.tint = tint;
        i.alpha = alpha;
        i.prm = prm;
        i.flags = flags;
        i.shadow = shadow;
        dyn.push_back(i);
    }
};

struct Engine {
    NS::AutoreleasePool* pool;
    MTL::Device* dev;
    MTL::CommandQueue* q;
    MTL::Library* lib;
    MTL::ComputePipelineState* psPrep;
    MTL::RenderPipelineState *psUnder, *psWater, *psStroke, *psBack, *psBright, *psBlur, *psPost;
    MTL::DepthStencilState *dsWrite, *dsTest, *dsNone;
    MTL::Texture *brush, *cT, *hT, *dT, *rcT, *rhT, *rdT, *b0, *b1, *outT, *backT;
    MTL::Buffer* outB;
    int W, H;
    static const uint CAP = 4400000, RCAP = 4600000;
    MTL::Buffer *vs[2], *key[2], *cnt[2], *ord[2], *chunkB, *instB, *tlasDesc, *tlasScratch = nullptr;
    MTL::AccelerationStructure* tlas = nullptr;
    size_t tlasSz = 0, scrSz = 0;
    std::vector<Part> parts;
    std::vector<Inst> stat;
    MTL::Buffer *sB = nullptr, *vB = nullptr, *iB = nullptr;
    std::vector<MTL::AccelerationStructure*> blas;
    NS::Array* blasArr = nullptr;
    size_t lastVis = 0;

    static NS::String* S(const std::string& s) { return NS::String::string(s.c_str(), NS::UTF8StringEncoding); }

    static void die(const char* w, NS::Error* e) {
        fprintf(stderr, "[Engine 渲染引擎] %s: %s\n", w, e ? e->localizedDescription()->utf8String() : "");
        exit(1);
    }

    MTL::Texture* tex(MTL::PixelFormat f, int w, int h, bool shared = false) {
        auto d = MTL::TextureDescriptor::texture2DDescriptor(f, w, h, false);
        d->setUsage(MTL::TextureUsageRenderTarget | MTL::TextureUsageShaderRead);
        d->setStorageMode(shared ? MTL::StorageModeShared : MTL::StorageModePrivate);
        return dev->newTexture(d);
    }

    MTL::RenderPipelineState* rps(const char* v, const char* f, std::vector<MTL::PixelFormat> cf, bool depth, bool blend) {
        auto d = MTL::RenderPipelineDescriptor::alloc()->init();
        d->setVertexFunction(lib->newFunction(S(v)));
        d->setFragmentFunction(lib->newFunction(S(f)));
        for (size_t i = 0; i < cf.size(); i++) {
            auto c = d->colorAttachments()->object(i);
            c->setPixelFormat(cf[i]);
            if (blend) {
                c->setBlendingEnabled(true);
                c->setSourceRGBBlendFactor(MTL::BlendFactorOne);
                c->setSourceAlphaBlendFactor(MTL::BlendFactorOne);
                c->setDestinationRGBBlendFactor(MTL::BlendFactorOneMinusSourceAlpha);
                c->setDestinationAlphaBlendFactor(MTL::BlendFactorOneMinusSourceAlpha);
            }
        }
        if (depth) d->setDepthAttachmentPixelFormat(MTL::PixelFormatDepth32Float);
        NS::Error* e = nullptr;
        auto p = dev->newRenderPipelineState(d, &e);
        if (!p) die(f, e);
        return p;
    }

    Engine(int w, int h, const std::string& dir) : W(w), H(h) {
        pool = NS::AutoreleasePool::alloc()->init();
        dev = MTL::CreateSystemDefaultDevice();
        q = dev->newCommandQueue();
        auto rd = [](const std::string& p) {
            std::ifstream f(p);
            std::stringstream s;
            s << f.rdbuf();
            return s.str();
        };
        std::string src = rd(dir + "/shaders.metal"), sh = rd(dir + "/shared.h");
        size_t k = sh.find("#pragma once");
        sh.erase(k, 12);
        src.replace(src.find("//@@SHARED@@"), 12, sh);
        auto co = MTL::CompileOptions::alloc()->init();
        co->setLanguageVersion(MTL::LanguageVersion3_2);
        NS::Error* e = nullptr;
        lib = dev->newLibrary(S(src), co, &e);
        if (!lib) die("着色器编译失败", e);
        psPrep = dev->newComputePipelineState(lib->newFunction(S("prep")), &e);
        if (!psPrep) die("prep", e);
        auto C = MTL::PixelFormatRGBA16Float, R = MTL::PixelFormatR16Float;
        psUnder = rps("underV", "underF", {C, R}, true, false);
        psWater = rps("waterV", "waterF", {C, R}, true, false);
        psStroke = rps("strokeV", "strokeF", {C, R}, true, true);
        psBack = rps("fsV", "backF", {C, R}, true, false);
        psBright = rps("fsV", "brightF", {C}, false, false);
        psBlur = rps("fsV", "blurF", {C}, false, false);
        psPost = rps("fsV", "postF", {MTL::PixelFormatRGBA8Unorm}, false, false);
        auto ds = [&](MTL::CompareFunction f, bool wr) {
            auto d = MTL::DepthStencilDescriptor::alloc()->init();
            d->setDepthCompareFunction(f);
            d->setDepthWriteEnabled(wr);
            return dev->newDepthStencilState(d);
        };
        dsWrite = ds(MTL::CompareFunctionGreater, true);
        dsTest = ds(MTL::CompareFunctionGreaterEqual, false);
        dsNone = ds(MTL::CompareFunctionAlways, false);
        cT = tex(C, W, H);
        hT = tex(R, W, H);
        dT = tex(MTL::PixelFormatDepth32Float, W, H);
        rcT = tex(C, W / 2, H / 2);
        rhT = tex(R, W / 2, H / 2);
        rdT = tex(MTL::PixelFormatDepth32Float, W / 2, H / 2);
        b0 = tex(C, W / 4, H / 4);
        b1 = tex(C, W / 4, H / 4);
        outT = tex(MTL::PixelFormatRGBA8Unorm, W, H);
        backT = tex(MTL::PixelFormatRGBA8Unorm_sRGB, W, H, true);
        outB = dev->newBuffer(size_t(W) * H * 4, MTL::ResourceStorageModeShared);
        for (int i = 0; i < 2; i++) {
            uint c = i ? RCAP : CAP;
            vs[i] = dev->newBuffer(size_t(c) * sizeof(VStroke), MTL::ResourceStorageModePrivate);
            key[i] = dev->newBuffer(size_t(c) * 4, MTL::ResourceStorageModeShared);
            ord[i] = dev->newBuffer(size_t(c) * 4, MTL::ResourceStorageModeShared);
            cnt[i] = dev->newBuffer(16, MTL::ResourceStorageModeShared);
        }
        chunkB = dev->newBuffer(sizeof(GChunk) * 400000, MTL::ResourceStorageModeShared);
        instB = dev->newBuffer(sizeof(GInst) * 80000, MTL::ResourceStorageModeShared);
        tlasDesc = dev->newBuffer(sizeof(MTL::AccelerationStructureInstanceDescriptor) * 80000, MTL::ResourceStorageModeShared);
        makeBrushes();
    }

    void makeBrushes() {
        auto d = MTL::TextureDescriptor::alloc()->init();
        d->setTextureType(MTL::TextureType2DArray);
        d->setPixelFormat(MTL::PixelFormatRG8Unorm);
        d->setWidth(BW);
        d->setHeight(BH);
        d->setArrayLength(B_COUNT);
        d->setMipmapLevelCount(8);
        d->setUsage(MTL::TextureUsageShaderRead);
        d->setStorageMode(MTL::StorageModeShared);
        brush = dev->newTexture(d);
        std::vector<uint8_t> px(size_t(BW) * BH * 2 * B_COUNT);
        uint8_t* pp = px.data();
        dispatch_apply(B_COUNT, DISPATCH_APPLY_AUTO, ^(size_t i) {
          makeBrush((int)i, pp + i * BW * BH * 2);
        });
        for (int i = 0; i < B_COUNT; i++) brush->replaceRegion(MTL::Region(0, 0, BW, BH), 0, i, pp + size_t(i) * BW * BH * 2, BW * 2, 0);
        auto cb = q->commandBuffer();
        auto b = cb->blitCommandEncoder();
        b->generateMipmaps(brush);
        b->endEncoding();
        cb->commit();
        cb->waitUntilCompleted();
    }

    int add(Part P) {
        finish(P);
        parts.push_back(std::move(P));
        return int(parts.size()) - 1;
    }

    void place(int part, const m4& M, f3 tint = V(1), bool shadow = true, uint flags = 0) {
        Inst i;
        i.part = part;
        i.M = M;
        i.tint = tint;
        i.shadow = shadow;
        i.flags = flags;
        stat.push_back(i);
    }

    // 上传静态数据并为每个网格建立光线追踪加速结构
    void upload() {
        size_t ns = 0, nv = 0, ni = 0;
        for (auto& p : parts) {
            p.s0 = ns;
            p.v0 = nv;
            p.i0 = ni;
            ns += p.s.size();
            nv += p.m.v.size();
            ni += p.m.i.size();
        }
        sB = dev->newBuffer(std::max<size_t>(ns, 1) * sizeof(GStroke), MTL::ResourceStorageModeShared);
        vB = dev->newBuffer(std::max<size_t>(nv, 1) * sizeof(MeshV), MTL::ResourceStorageModeShared);
        iB = dev->newBuffer(std::max<size_t>(ni, 1) * 4, MTL::ResourceStorageModeShared);
        for (auto& p : parts) {
            memcpy((GStroke*)sB->contents() + p.s0, p.s.data(), p.s.size() * sizeof(GStroke));
            memcpy((MeshV*)vB->contents() + p.v0, p.m.v.data(), p.m.v.size() * sizeof(MeshV));
            memcpy((uint32_t*)iB->contents() + p.i0, p.m.i.data(), p.m.i.size() * 4);
        }
        auto cb = q->commandBuffer();
        auto en = cb->accelerationStructureCommandEncoder();
        std::vector<NS::Object*> arr;
        for (auto& p : parts)
            if (p.proxy && !p.m.i.empty()) {
                auto g = MTL::AccelerationStructureTriangleGeometryDescriptor::alloc()->init();
                g->setVertexBuffer(vB);
                g->setVertexBufferOffset(p.v0 * sizeof(MeshV));
                g->setVertexStride(sizeof(MeshV));
                g->setVertexFormat(MTL::AttributeFormatFloat3);
                g->setIndexBuffer(iB);
                g->setIndexBufferOffset(p.i0 * 4);
                g->setIndexType(MTL::IndexTypeUInt32);
                g->setTriangleCount(p.m.i.size() / 3);
                g->setOpaque(true);
                auto d = MTL::PrimitiveAccelerationStructureDescriptor::alloc()->init();
                d->setGeometryDescriptors(NS::Array::array(g));
                auto sz = dev->accelerationStructureSizes(d);
                auto as = dev->newAccelerationStructure(sz.accelerationStructureSize);
                auto sc = dev->newBuffer(sz.buildScratchBufferSize, MTL::ResourceStorageModePrivate);
                en->buildAccelerationStructure(as, d, sc, 0);
                p.blas = (int)blas.size();
                blas.push_back(as);
                arr.push_back(as);
            }
        en->endEncoding();
        cb->commit();
        cb->waitUntilCompleted();
        blasArr = NS::Array::array(arr.data(), arr.size())->retain();
        fprintf(stderr, "[Engine 渲染引擎] 笔触 %.2fM，三角形 %.2fM，部件 %zu，静态实例 %zu\n", ns / 1e6, ni / 3e6, parts.size(),
                stat.size());
    }

    static void radix(const float* k, uint32_t* out, size_t n) { // 并行基数排序：按深度由远到近
        static std::vector<uint32_t> ka, kb, ia;
        ka.resize(n);
        kb.resize(n);
        ia.resize(n);
        uint32_t *A = ka.data(), *B = kb.data(), *I = out, *J = ia.data();
        const size_t T = 16;
        size_t bs = n / T + 1;
        {
            uint32_t *A_ = A, *I_ = I;
            dispatch_apply(T, DISPATCH_APPLY_AUTO, ^(size_t t) {
              for (size_t i = t * bs; i < std::min(n, (t + 1) * bs); i++) {
                  uint32_t u;
                  memcpy(&u, k + i, 4);
                  A_[i] = (u >> 31) ? ~u : (u | 0x80000000u);
                  I_[i] = (uint32_t)i;
              }
            });
        }
        for (int ps = 0; ps < 4; ps++) {
            int sh = ps * 8;
            std::vector<uint32_t> hist(T * 256, 0);
            uint32_t* hp = hist.data();
            uint32_t *A_ = A, *B_ = B, *I_ = I, *J_ = J;
            dispatch_apply(T, DISPATCH_APPLY_AUTO, ^(size_t t) {
              for (size_t i = t * bs; i < std::min(n, (t + 1) * bs); i++) hp[t * 256 + ((A_[i] >> sh) & 255)]++;
            });
            uint32_t s = 0;
            for (int b = 0; b < 256; b++)
                for (size_t t = 0; t < T; t++) {
                    uint32_t c = hp[t * 256 + b];
                    hp[t * 256 + b] = s;
                    s += c;
                }
            dispatch_apply(T, DISPATCH_APPLY_AUTO, ^(size_t t) {
              uint32_t* h = hp + t * 256;
              for (size_t i = t * bs; i < std::min(n, (t + 1) * bs); i++) {
                  uint32_t j = h[(A_[i] >> sh) & 255]++;
                  B_[j] = A_[i];
                  J_[j] = I_[i];
              }
            });
            std::swap(A, B);
            std::swap(I, J);
        }
    }

    void setBack(const uint8_t* rgba) { backT->replaceRegion(MTL::Region(0, 0, W, H), 0, rgba, W * 4); }

    const uint8_t* render(Frame& F, int frameNo) {
        auto fp = NS::AutoreleasePool::alloc()->init();
        std::vector<const Inst*> list;
        list.reserve(stat.size() + F.dyn.size());
        // 有网格的实例排在前面，使光线命中的编号与实例表一致
        for (int ps = 0; ps < 2; ps++)
            for (auto* v : {&stat, &F.dyn})
                for (auto& i : *v) {
                    bool has = parts[i.part].blas >= 0 && i.shadow && i.alpha > .3f;
                    if (has == (ps == 0)) list.push_back(&i);
                }
        GInst* gi = (GInst*)instB->contents();
        auto* td = (MTL::AccelerationStructureInstanceDescriptor*)tlasDesc->contents();
        size_t nt = 0;
        GUni U{};
        f3 fw = norm(F.look - F.eye), rt = norm(simd_cross(fw, F.up)), up = simd_cross(rt, fw);
        float foc = H * .5f / tanf(F.fov * PI / 360);
        auto p4 = [](f3 a, float w) {
            return pf4(simd_make_float4(a, w));
        };
        U.eye = p4(F.eye, 0);
        U.right = p4(rt, 0);
        U.up = p4(up, 0);
        U.fwd = p4(fw, foc);
        U.res = pf4(f4{(float)W, (float)H, .08f, F.t});
        U.sunDir = p4(norm(F.sunDir), F.sunSize);
        U.sunCol = p4(F.sunCol, F.rim);
        U.skyTop = p4(F.skyTop, 0);
        U.skyMid = p4(F.skyMid, 0);
        U.skyHor = p4(F.skyHor, 0);
        U.ground = p4(F.ground, 0);
        U.fogCol = p4(F.fogCol, 0);
        U.fogPrm = pf4(f4{F.fogD, F.fogS, F.fogMax, F.fogSun});
        U.waterDeep = p4(F.waterDeep, 0);
        U.waterPrm = pf4(f4{F.waterF, F.waterDistort, F.waterAmp, F.water ? 1.f : 0.f});
        f2 wd = simd_normalize(F.windDir);
        U.wind = pf4(f4{wd.x, wd.y, F.wind, F.windF});
        U.paint = pf4(f4{F.paint, F.paintC.x, F.paintC.y, F.paintR});
        U.post = pf4(f4{F.vig, F.paper, F.impasto, F.bloom});
        U.grade = pf4(f4{F.expo, F.satu, F.warm, F.contrast});
        U.misc = pf4(f4{F.ambK, (float)F.ambRays, (float)F.sunRays, 0});
        U.nRing = std::min<size_t>(24, F.rings.size());
        for (uint i = 0; i < U.nRing; i++) U.ring[i] = F.rings[i];
        U.frame = frameNo;
        U.hasBack = F.hasBack;
        GUni UR = U;
        UR.eye = p4(V(F.eye.x, -F.eye.y, F.eye.z), 0);
        UR.right = p4(V(rt.x, -rt.y, rt.z), 0);
        UR.up = p4(V(up.x, -up.y, up.z), 0);
        UR.fwd = p4(V(fw.x, -fw.y, fw.z), foc / 2);
        UR.res = pf4(f4{W / 2.f, H / 2.f, .08f, F.t});
        UR.misc.w = 1;
        UR.misc.y = 8;
        UR.misc.z = 4;
        UR.paint.x = 9;
        GChunk* ch = (GChunk*)chunkB->contents();
        uint nc[2] = {0, 0};
        std::vector<GChunk> rch;
        float tx = tanf(F.fov * PI / 360) * W / H * 1.05f, ty = tanf(F.fov * PI / 360) * 1.05f;
        for (size_t k = 0; k < list.size(); k++) {
            const Inst& I = *list[k];
            const Part& P = parts[I.part];
            GInst& g = gi[k];
            float sc = cbrtf(fabsf(simd_determinant(I.M)));
            g.m0 = pf4(I.M.columns[0]);
            g.m1 = pf4(I.M.columns[1]);
            g.m2 = pf4(I.M.columns[2]);
            g.m3 = pf4(I.M.columns[3]);
            g.tint = p4(I.tint, I.alpha);
            g.prm = pf4(I.prm);
            g.avg = p4(P.avg, 0);
            g.part = I.part;
            g.flags = I.flags | (F.keepCast && k >= stat.size() ? F_KEEP : 0u);
            g.scale = sc;
            g.phase = 0;
            if (P.blas >= 0 && I.shadow && !(I.flags & F_ONLYREF) && I.alpha > .3f) {
                auto& D = td[nt++];
                for (int c = 0; c < 4; c++)
                    for (int r = 0; r < 3; r++) D.transformationMatrix.columns[c][r] = I.M.columns[c][r];
                D.options = MTL::AccelerationStructureInstanceOptionOpaque;
                D.mask = 0xFF;
                D.intersectionFunctionTableOffset = 0;
                D.accelerationStructureIndex = P.blas;
            }
            f3 c = mp(I.M, P.ctr);
            float r =
                P.rad *
                    std::max(simd_length(I.M.columns[0].xyz), std::max(simd_length(I.M.columns[1].xyz), simd_length(I.M.columns[2].xyz))) *
                    1.15f +
                .2f;
            auto vis = [&](f3 e, f3 fw_, f3 rt_, f3 up_) {
                f3 d = c - e;
                float z = simd_dot(d, fw_);
                if (z < -r) return false;
                float x = fabsf(simd_dot(d, rt_)), y = fabsf(simd_dot(d, up_));
                return x - r * 1.5f < std::max(z, 0.f) * tx + r * .2f && y - r * 1.3f < std::max(z, 0.f) * ty + r * .2f;
            };
            bool a = vis(F.eye, fw, rt, up),
                 b = F.water && c.y + r > 0 &&
                     vis(V(F.eye.x, -F.eye.y, F.eye.z), V(fw.x, -fw.y, fw.z), V(rt.x, -rt.y, rt.z), V(up.x, -up.y, up.z));
            bool isW = !P.s.empty() && (P.s[0].flags & F_WATER);
            if (I.flags & F_ONLYREF) a = false;
            if (I.flags & F_NOREF) b = false;
            for (uint s = 0; s < P.s.size(); s += 256) {
                GChunk C{(uint)k, P.s0 + s, std::min<uint>(256, (uint)P.s.size() - s), 0};
                if (a) ch[nc[0]++] = C;
                if (b && !isW) rch.push_back(C);
            }
        }
        nc[1] = (uint)rch.size();
        memcpy(ch + nc[0], rch.data(), rch.size() * sizeof(GChunk));
        // 1. 建场景加速结构并逐笔打光
        auto cb = q->commandBuffer();
        auto id = MTL::InstanceAccelerationStructureDescriptor::alloc()->init()->autorelease();
        id->setInstancedAccelerationStructures(blasArr);
        id->setInstanceCount(nt);
        id->setInstanceDescriptorBuffer(tlasDesc);
        auto sz = dev->accelerationStructureSizes(id);
        if (sz.accelerationStructureSize > tlasSz) {
            if (tlas) tlas->release();
            tlasSz = sz.accelerationStructureSize * 1.2;
            tlas = dev->newAccelerationStructure(tlasSz);
        }
        if (sz.buildScratchBufferSize > scrSz) {
            if (tlasScratch) tlasScratch->release();
            scrSz = sz.buildScratchBufferSize * 1.2;
            tlasScratch = dev->newBuffer(scrSz, MTL::ResourceStorageModePrivate);
        }
        auto ae = cb->accelerationStructureCommandEncoder();
        ae->buildAccelerationStructure(tlas, id, tlasScratch, 0);
        ae->endEncoding();
        int passes = F.water ? 2 : 1;
        auto ce = cb->computeCommandEncoder();
        ce->setComputePipelineState(psPrep);
        for (auto b : blas) ce->useResource(b, MTL::ResourceUsageRead);
        for (int i = 0; i < passes; i++) {
            *(uint*)cnt[i]->contents() = 0;
            ce->setBytes(i ? &UR : &U, sizeof(GUni), 0);
            ce->setBuffer(sB, 0, 1);
            ce->setBuffer(instB, 0, 2);
            ce->setBuffer(chunkB, i ? nc[0] * sizeof(GChunk) : 0, 3);
            ce->setBuffer(vs[i], 0, 4);
            ce->setBuffer(cnt[i], 0, 5);
            ce->setAccelerationStructure(tlas, 6);
            ce->setBuffer(key[i], 0, 7);
            uint cap = i ? RCAP : CAP;
            ce->setBytes(&cap, 4, 8);
            if (nc[i]) ce->dispatchThreadgroups(MTL::Size(nc[i], 1, 1), MTL::Size(256, 1, 1));
        }
        ce->endEncoding();
        cb->commit();
        cb->waitUntilCompleted();
        if (cb->status() == MTL::CommandBufferStatusError) die("打光阶段", cb->error());
        uint n[2] = {0, 0};
        for (int i = 0; i < passes; i++) {
            n[i] = *(uint*)cnt[i]->contents();
            uint cap = i ? RCAP : CAP;
            if (n[i] > cap) {
                fprintf(stderr, "[Engine 渲染引擎] 可见笔触 %u 超过上限 %u\n", n[i], cap);
                n[i] = cap;
            }
            if (n[i]) radix((float*)key[i]->contents(), (uint32_t*)ord[i]->contents(), n[i]);
        }
        lastVis = n[0];
        // 2. 倒影、主画面、后期
        cb = q->commandBuffer();
        for (int ps = passes - 1; ps >= 0; ps--) {
            bool R = ps == 1;
            GUni& X = R ? UR : U;
            auto rp = MTL::RenderPassDescriptor::alloc()->init()->autorelease();
            auto c0 = rp->colorAttachments()->object(0), c1 = rp->colorAttachments()->object(1);
            c0->setTexture(R ? rcT : cT);
            c1->setTexture(R ? rhT : hT);
            for (auto c : {c0, c1}) {
                c->setLoadAction(MTL::LoadActionClear);
                c->setStoreAction(MTL::StoreActionStore);
            }
            auto dd = rp->depthAttachment();
            dd->setTexture(R ? rdT : dT);
            dd->setLoadAction(MTL::LoadActionClear);
            dd->setClearDepth(0);
            dd->setStoreAction(MTL::StoreActionDontCare);
            auto e = cb->renderCommandEncoder(rp);
            e->setVertexBytes(&X, sizeof(GUni), 0);
            e->setFragmentBytes(&X, sizeof(GUni), 0);
            e->setRenderPipelineState(psBack);
            e->setDepthStencilState(dsNone);
            e->setFragmentTexture(backT, 0);
            e->drawPrimitives(MTL::PrimitiveTypeTriangle, NS::UInteger(0), NS::UInteger(3));
            e->setRenderPipelineState(psUnder);
            e->setDepthStencilState(dsWrite);
            for (size_t k = 0; k < list.size(); k++) {
                const Part& P = parts[list[k]->part];
                if (P.m.i.empty() || !P.under || !list[k]->under || (list[k]->flags & (R ? F_NOREF : F_ONLYREF)) ||
                    list[k]->prm.x > .02f && list[k]->alpha > 0 && !(P.s.size() && (P.s[0].flags & F_EYE)))
                    continue;
                e->setVertexBuffer(vB, P.v0 * sizeof(MeshV), 1);
                e->setVertexBuffer(instB, k * sizeof(GInst), 2);
                e->drawIndexedPrimitives(MTL::PrimitiveTypeTriangle, P.m.i.size(), MTL::IndexTypeUInt32, iB, P.i0 * 4);
            }
            if (!R && F.water) {
                e->setRenderPipelineState(psWater);
                e->setFragmentTexture(rcT, 0);
                e->drawPrimitives(MTL::PrimitiveTypeTriangleStrip, NS::UInteger(0), NS::UInteger(4));
            }
            e->setRenderPipelineState(psStroke);
            e->setDepthStencilState(dsTest);
            e->setVertexBuffer(vs[ps], 0, 1);
            e->setVertexBuffer(ord[ps], 0, 2);
            e->setFragmentTexture(brush, 0);
            e->setFragmentTexture(R ? b0 : rcT, 1);
            if (n[ps]) e->drawPrimitives(MTL::PrimitiveTypeTriangleStrip, NS::UInteger(0), NS::UInteger(10), NS::UInteger(n[ps]));
            e->endEncoding();
        }
        auto full = [&](MTL::RenderPipelineState* p, MTL::Texture* dst, std::vector<MTL::Texture*> src, const void* by, size_t nb) {
            auto rp = MTL::RenderPassDescriptor::alloc()->init()->autorelease();
            auto c = rp->colorAttachments()->object(0);
            c->setTexture(dst);
            c->setLoadAction(MTL::LoadActionDontCare);
            c->setStoreAction(MTL::StoreActionStore);
            auto e = cb->renderCommandEncoder(rp);
            e->setRenderPipelineState(p);
            for (size_t i = 0; i < src.size(); i++) e->setFragmentTexture(src[i], i);
            if (nb) e->setFragmentBytes(by, nb, 0);
            e->drawPrimitives(MTL::PrimitiveTypeTriangle, NS::UInteger(0), NS::UInteger(3));
            e->endEncoding();
        };
        full(psBright, b0, {cT}, nullptr, 0);
        float s = 2.2f;
        for (int k = 0; k < 2; k++) {
            f2 dx = {s * (k + 1) / W * (H / 540.f), 0}, dy = {0, s * (k + 1) / H * (H / 540.f)};
            full(psBlur, b1, {b0}, &dx, 8);
            full(psBlur, b0, {b1}, &dy, 8);
        }
        full(psPost, outT, {cT, hT, b0}, &U, sizeof(GUni));
        auto bl = cb->blitCommandEncoder();
        bl->copyFromTexture(outT, 0, 0, MTL::Origin(0, 0, 0), MTL::Size(W, H, 1), outB, 0, W * 4, W * H * 4);
        bl->endEncoding();
        cb->commit();
        cb->waitUntilCompleted();
        if (cb->status() == MTL::CommandBufferStatusError) die("绘制阶段", cb->error());
        fp->release();
        return (const uint8_t*)outB->contents();
    }
};
