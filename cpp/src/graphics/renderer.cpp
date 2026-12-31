// ============================================================
//  PyRecT3D — renderer.cpp
//  渲染器实现：2D/3D 图元、Cube/ScreenCube、帧导出、抗锯齿开关
//  双路径：开启 PYRECT3D_WITH_GL 且 gladLoadGL 成功 → 真实 OpenGL（gl_backend）；
//          否则自动回落到内置软件光栅化，无 GPU / 无上下文环境也能跑测试。
// ============================================================
#include <PyRecT3D/renderer.h>
#include <PyRecT3D/core.h>
#include "gl_backend.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

namespace pyrect3d {

namespace {

// ---------- 内置 5x7 点阵字体（ASCII 子集：0-9 A-Z 与几个常用符号） ----------
struct Glyph { char ch; unsigned char rows[7]; };
const Glyph kFont[] = {
    {' ', {0x00,0x00,0x00,0x00,0x00,0x00,0x00}},
    {'.', {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}},
    {'-', {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}},
    {'_', {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}},
    {':', {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}},
    {'/', {0x01,0x02,0x02,0x04,0x08,0x08,0x10}},
    {'0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}},
    {'1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
    {'2', {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}},
    {'3', {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}},
    {'4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}},
    {'5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
    {'6', {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}},
    {'7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
    {'8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}},
    {'9', {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
    {'A', {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
    {'C', {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}},
    {'D', {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}},
    {'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}},
    {'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
    {'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}},
    {'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'I', {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}},
    {'J', {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}},
    {'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11}},
    {'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
    {'M', {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}},
    {'N', {0x11,0x11,0x19,0x15,0x13,0x11,0x11}},
    {'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}},
    {'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
    {'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}},
    {'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
    {'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}},
    {'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
    {'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}},
    {'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
    {'W', {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}},
    {'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
    {'Y', {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}},
    {'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
};

const Glyph* findGlyph(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (const Glyph& g : kFont) if (g.ch == c) return &g;
    return nullptr;
}

} // namespace

// 软件帧缓冲（RGB）
struct Framebuffer {
    int w = 0, h = 0;
    std::vector<unsigned char> rgb;
    void resize(int w_, int h_) {
        w = w_; h = h_; rgb.assign((size_t)w*h*3, 0);
    }
    void clear(float r, float g, float b) {
        unsigned char ur = (unsigned char)(clamp01(r)*255);
        unsigned char ug = (unsigned char)(clamp01(g)*255);
        unsigned char ub = (unsigned char)(clamp01(b)*255);
        for (int i = 0; i < w*h; ++i) { rgb[i*3]=ur; rgb[i*3+1]=ug; rgb[i*3+2]=ub; }
    }
    static float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
    void put(int x, int y, float r, float g, float b) {
        if (x<0||y<0||x>=w||y>=h) return;
        int i=(y*w+x)*3;
        rgb[i]=(unsigned char)(clamp01(r)*255);
        rgb[i+1]=(unsigned char)(clamp01(g)*255);
        rgb[i+2]=(unsigned char)(clamp01(b)*255);
    }
    void rect(float x, float y, float rw, float rh, float r, float g, float b) {
        int x0 = (int)std::floor(x), y0 = (int)std::floor(y);
        int x1 = (int)std::ceil(x + rw), y1 = (int)std::ceil(y + rh);
        if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
        if (x1 > w) x1 = w; if (y1 > h) y1 = h;
        for (int j = y0; j < y1; ++j)
            for (int i = x0; i < x1; ++i)
                put(i, j, r, g, b);
    }
};

struct Renderer::Impl {
    Framebuffer fb;
    RenderMode mode = RenderMode::Forward;
    float clearR=0.15f, clearG=0.15f, clearB=0.2f;
    bool aa = false;
    bool useGL = false;      // true = 走 gl_backend 真实渲染，false = 软件光栅化
};

Renderer::Renderer() : impl_(new Impl()) {}
Renderer::~Renderer() { delete impl_; }

bool Renderer::init(int width, int height) {
    if (width <= 0) width = 1;
    if (height <= 0) height = 1;
    impl_->fb.resize(width, height);
    // 有当前上下文时尝试真实 GL；失败（未编译 GL 后端 / 驱动不支持）自动回落
    impl_->useGL = gl::init(width, height);
    if (impl_->useGL) gl::resize(width, height);
    return true;
}
void Renderer::shutdown() { gl::shutdown(); impl_->useGL = false; }
void Renderer::setMode(RenderMode m) { impl_->mode = m; }
RenderMode Renderer::mode() const { return impl_->mode; }
void Renderer::setClearColor(float r, float g, float b, float a) { (void)a; impl_->clearR=r; impl_->clearG=g; impl_->clearB=b; }

void Renderer::beginFrame() {
    if (impl_->useGL) {
        gl::beginFrame(impl_->clearR, impl_->clearG, impl_->clearB, 1.0f);
        return;
    }
    impl_->fb.clear(impl_->clearR, impl_->clearG, impl_->clearB);
}
void Renderer::endFrame() {
    if (impl_->useGL) gl::endFrame();
}
int Renderer::width() const { return impl_->fb.w; }
int Renderer::height() const { return impl_->fb.h; }

void Renderer::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    impl_->fb.resize(width, height);
    if (impl_->useGL) gl::resize(width, height);
}

// 3D 实体：GL 路径走真矩阵管线，软件路径做投影演示
void Renderer::drawEntity(const Entity& e) {
    if (impl_->useGL) {
        const float aspect = impl_->fb.h > 0
                           ? (float)impl_->fb.w / (float)impl_->fb.h : 1.0f;
        Mat4 proj = Mat4::perspective(60.f, aspect, 0.1f, 200.f);
        Mat4 view = Mat4::lookAt(Vec3(0,0,0), Vec3(0,0,-1), Vec3(0,1,0));
        Mat4 vp   = proj * view;
        Vec3 rot = e.rotation();
        Mat4 model = Mat4::translation(e.position())
                   * Mat4::rotationZ(rot.z) * Mat4::rotationY(rot.y) * Mat4::rotationX(rot.x)
                   * Mat4::scale(e.scale());
        gl::drawCube(model.m, vp.m, impl_->mode == RenderMode::Wireframe);
        return;
    }

    Vec3 pos = e.position();
    float depth = -pos.z;
    if (depth <= 0.1f) return;
    float f = 500.f;
    float sx = impl_->fb.w/2 + pos.x * f / depth;
    float sy = impl_->fb.h/2 - pos.y * f / depth;
    float s = e.scale().x * f / depth;
    if (s <= 0) return;
    // 绘制一个简单方框表示实体（演示线框）
    int cx = (int)sx, cy = (int)sy, r = (int)(s * 0.5f);
    if (r < 1) r = 1;
    for (int dx = -r; dx <= r; ++dx) {
        impl_->fb.put(cx+dx, cy-r, 1,1,1);
        impl_->fb.put(cx+dx, cy+r, 1,1,1);
    }
    for (int dy = -r; dy <= r; ++dy) {
        impl_->fb.put(cx-r, cy+dy, 1,1,1);
        impl_->fb.put(cx+r, cy+dy, 1,1,1);
    }
}

void Renderer::drawScreenRect(float x, float y, float w, float h) {
    drawRect(x, y, w, h, 1, 1, 1, 1);
}

void Renderer::drawRect(float x, float y, float w, float h,
                        float r, float g, float b, float a) {
    if (w <= 0 || h <= 0) return;
    if (impl_->useGL) {
        gl::drawScreenRect(x, y, w, h, r, g, b, a);
        return;
    }
    // 软件路径：与清屏底色按 alpha 混合
    int x0 = (int)std::floor(x), y0 = (int)std::floor(y);
    int x1 = (int)std::ceil(x + w), y1 = (int)std::ceil(y + h);
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 > impl_->fb.w) x1 = impl_->fb.w;
    if (y1 > impl_->fb.h) y1 = impl_->fb.h;
    if (a < 0.f) a = 0.f; if (a > 1.f) a = 1.f;
    for (int j = y0; j < y1; ++j) {
        for (int i = x0; i < x1; ++i) {
            int idx = (j * impl_->fb.w + i) * 3;
            float dr = impl_->fb.rgb[idx]   / 255.f;
            float dg = impl_->fb.rgb[idx+1] / 255.f;
            float db = impl_->fb.rgb[idx+2] / 255.f;
            impl_->fb.put(i, j,
                          dr * (1 - a) + r * a,
                          dg * (1 - a) + g * a,
                          db * (1 - a) + b * a);
        }
    }
}

void Renderer::drawText(float x, float y, const std::string& text, float pixelSize,
                        float r, float g, float b) {
    if (pixelSize < 1.f) pixelSize = 1.f;
    const float adv = 6.f * pixelSize;
    float cx = x;
    for (char ch : text) {
        if (ch == '\n') { y += 9.f * pixelSize; cx = x; continue; }
        const Glyph* gp = findGlyph(ch);
        if (gp) {
            for (int row = 0; row < 7; ++row) {
                unsigned char bits = gp->rows[row];
                for (int col = 0; col < 5; ++col) {
                    if (bits & (1u << (4 - col))) {
                        drawRect(cx + col * pixelSize, y + row * pixelSize,
                                 pixelSize, pixelSize, r, g, b, 1.f);
                    }
                }
            }
        } else {
            // 非 ASCII（如中文）：画一个占位方框
            drawRect(cx, y + pixelSize, 4.f * pixelSize, 5.f * pixelSize, r, g, b, 0.6f);
        }
        cx += adv;
    }
}

void Renderer::setAntiAliasing(bool on) { impl_->aa = on; }

bool Renderer::saveFrame(const std::string& path) {
    // GL 路径：glReadPixels 回读并翻转行序；软件路径：直接导出软件帧缓冲
    int w = impl_->fb.w, h = impl_->fb.h;
    std::vector<unsigned char> rgb;
    if (impl_->useGL) {
        if (!gl::readPixels(w, h, rgb)) return false;
    } else {
        rgb = impl_->fb.rgb;
    }
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f << "P6\n" << w << " " << h << "\n255\n";
    f.write((const char*)rgb.data(), (std::streamsize)rgb.size());
    return f.good();
}

// ---------- 图元 ----------
Cube::Cube(const Vec3& position, const Vec3& scale)
    : Entity(0) { setPosition(position); setScale(scale); }
Cube::~Cube() {}

ScreenCube::ScreenCube(float x, float y, float w, float h)
    : Entity(0) { setPosition(Vec3(x,y,0)); setScale(Vec3(w,h,1)); }
ScreenCube::~ScreenCube() {}
float ScreenCube::x() const { return position().x; }
float ScreenCube::y() const { return position().y; }
float ScreenCube::width() const { return scale().x; }
float ScreenCube::height() const { return scale().y; }

// ---------- 软光追 ----------
struct SoftRayTracer::Impl {
    struct Box { Vec3 min, max; Vec3 color; };
    std::vector<Box> boxes;

    static float hash3(float x, float y, float z) {
        float h = std::sin(x * 12.9898f + y * 78.233f + z * 37.719f) * 43758.5453f;
        return h - std::floor(h);
    }
};

SoftRayTracer::SoftRayTracer() : impl_(new Impl()) {}
SoftRayTracer::~SoftRayTracer() { delete impl_; }

bool SoftRayTracer::render(const Scene& scene, int w, int h, std::vector<unsigned char>& outRGB) {
    if (w <= 0 || h <= 0) return false;
    outRGB.assign((size_t)w*h*3, 0);
    impl_->boxes.clear();

    // 从场景收集所有实体的 AABB 作为待追踪几何体（按位置生成一个稳定的伪彩色）
    scene.forEach([this](std::int64_t id, Entity& e) {
        AABB b = e.bounds();
        Impl::Box box;
        box.min = b.min; box.max = b.max;
        float seed = (float)(id % 97) * 0.37f;
        box.color = Vec3(0.35f + 0.65f * Impl::hash3(seed, 1.3f, 2.1f),
                         0.35f + 0.65f * Impl::hash3(seed, 4.7f, 5.9f),
                         0.35f + 0.65f * Impl::hash3(seed, 7.1f, 8.3f));
        impl_->boxes.push_back(box);
    });

    const Vec3 camPos(0, 0, 0);
    const Vec3 lightDir = Vec3(0.4f, 0.7f, -0.5f).normalized();
    const Vec3 skyTop(0.10f, 0.12f, 0.20f);
    const Vec3 skyBottom(0.35f, 0.38f, 0.50f);

    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            float u = (i - w * 0.5f) / (float)h;
            float v = (h * 0.5f - j) / (float)h;
            Ray ray(camPos, Vec3(u, v, -1.f).normalized());

            float bestT = 1e30f;
            int bestBox = -1;
            Vec3 bestNormal(0, 1, 0);
            for (size_t k = 0; k < impl_->boxes.size(); ++k) {
                const Impl::Box& b = impl_->boxes[k];
                AABB aabb(b.min, b.max);
                float tN = 0, tF = 0;
                if (!aabb.intersect(ray, tN, tF)) continue;
                float t = (tN > 0.f) ? tN : tF;
                if (t > 0.001f && t < bestT) {
                    bestT = t;
                    bestBox = (int)k;
                    Vec3 p = ray.origin + ray.direction * t;
                    Vec3 c = (b.min + b.max) * 0.5f;
                    Vec3 ext = (b.max - b.min) * 0.5f;
                    float dx = ext.x - std::fabs(p.x - c.x);
                    float dy = ext.y - std::fabs(p.y - c.y);
                    float dz = ext.z - std::fabs(p.z - c.z);
                    if (dx <= dy && dx <= dz) bestNormal = Vec3(p.x < c.x ? -1.f : 1.f, 0, 0);
                    else if (dy <= dz)         bestNormal = Vec3(0, p.y < c.y ? -1.f : 1.f, 0);
                    else                       bestNormal = Vec3(0, 0, p.z < c.z ? -1.f : 1.f);
                }
            }

            Vec3 color;
            if (bestBox >= 0) {
                Vec3 base = impl_->boxes[bestBox].color;
                float diff = std::max(0.f, bestNormal.dot(lightDir));
                float shade = 0.25f + 0.75f * diff;
                // 简单镜面高光
                Vec3 viewDir = ray.direction * -1.f;
                Vec3 halfV = (lightDir + viewDir).normalized();
                float spec = std::pow(std::max(0.f, bestNormal.dot(halfV)), 24.f) * 0.35f;
                color = Vec3(base.x * shade + spec, base.y * shade + spec, base.z * shade + spec);
            } else {
                float t = (j / (float)h);
                color = Vec3(skyTop.x + (skyBottom.x - skyTop.x) * t,
                             skyTop.y + (skyBottom.y - skyTop.y) * t,
                             skyTop.z + (skyBottom.z - skyTop.z) * t);
            }
            size_t idx = ((size_t)j * w + i) * 3;
            outRGB[idx]   = (unsigned char)(std::min(1.f, std::max(0.f, color.x)) * 255);
            outRGB[idx+1] = (unsigned char)(std::min(1.f, std::max(0.f, color.y)) * 255);
            outRGB[idx+2] = (unsigned char)(std::min(1.f, std::max(0.f, color.z)) * 255);
        }
    }
    return true;
}

} // namespace pyrect3d
