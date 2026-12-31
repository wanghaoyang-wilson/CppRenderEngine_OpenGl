// ============================================================
//  PyRecT3D — cpp/src/graphics/gl_backend.cpp
//  OpenGL 3.3 Core / GLES 3.0 硬后端实现
//
//  只做三件事：
//    1. 用 glad 加载入口并建立一次性的 VAO/VBO/EBO；
//    2. 提供极简 shader（立方体 / 2D 纯色矩形 / 2D 纹理矩形）；
//    3. 把 beginFrame / endFrame 与清屏、深度、混合状态管住。
//
//  所有 GL 调用都发生在本进程的渲染主线程（详见 docs/API.md §14.1）。
// ============================================================
#include "gl_backend.h"

#if defined(PYRECT3D_WITH_GL) && (PYRECT3D_WITH_GL)

#include "../../third_party/glad/glad.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

// 桌面 GL 3.3 Core 用 "#version 330 core"，GLES3 / WebGL2 用 "#version 300 es"
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || defined(PYRECT3D_GL_ES)
#  define PYR3D_GLSL_HEADER   "#version 300 es\n"
#  define PYR3D_GLSL_PRECISION "precision mediump float;\n"
#else
#  define PYR3D_GLSL_HEADER   "#version 330 core\n"
#  define PYR3D_GLSL_PRECISION ""
#endif

namespace pyrect3d {
namespace gl {
namespace {

struct Backend {
    bool ready = false;
    int  w = 0, h = 0;

    GLuint cubeVao = 0, cubeVbo = 0, cubeEbo = 0;
    GLuint quadVao = 0, quadVbo = 0;
    GLuint texVao = 0, texVbo = 0;

    GLuint cubeProg = 0, quadProg = 0, texProg = 0;
    GLint  cubeMvp = -1,  cubeModel = -1, cubeWire = -1;
    GLint  quadMvp = -1,  quadColor = -1;
    GLint  texMvp = -1,   texSampler = -1, texAlpha = -1;

    std::unordered_map<std::int64_t, GLuint> textures;
};

Backend g;

// ---------------- shader 工具 ----------------
GLuint compile(GLenum type, const char* src, const char* tag) {
    if (!glad_glCreateShader) return 0;
    GLuint s = glCreateShader(type);
    if (!s) return 0;
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);

    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        if (len > 0) {
            std::vector<char> log((size_t)len + 1, '\0');
            glGetShaderInfoLog(s, len, NULL, &log[0]);
            fprintf(stderr, "[PyRecT3D][gl] %s shader 编译失败: %s\n", tag, &log[0]);
        }
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint link(const char* vs, const char* fs, const char* tag) {
    GLuint v = compile(GL_VERTEX_SHADER, vs, tag);
    GLuint f = compile(GL_FRAGMENT_SHADER, fs, tag);
    if (!v || !f) { if (v) glDeleteShader(v); if (f) glDeleteShader(f); return 0; }

    GLuint p = glCreateProgram();
    if (!p) { glDeleteShader(v); glDeleteShader(f); return 0; }

    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);

    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    glDeleteShader(v);
    glDeleteShader(f);

    if (!ok) {
        GLint len = 0;
        glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
        if (len > 0) {
            std::vector<char> log((size_t)len + 1, '\0');
            glGetProgramInfoLog(p, len, NULL, &log[0]);
            fprintf(stderr, "[PyRecT3D][gl] %s program 链接失败: %s\n", tag, &log[0]);
        }
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

// ---------------- 内置 shader（GLSL 330 core / ES 300 共用） ----------------
static const char* kCubeVS =
    PYR3D_GLSL_HEADER
    "layout(location=0) in vec3 aPos;\n"
    "layout(location=1) in vec3 aColor;\n"
    "uniform mat4 uMvp;\n"
    "out vec3 vColor;\n"
    "void main(){ vColor = aColor; gl_Position = uMvp * vec4(aPos, 1.0); }\n";

static const char* kCubeFS =
    PYR3D_GLSL_HEADER
    PYR3D_GLSL_PRECISION
    "in vec3 vColor;\n"
    "out vec4 fragColor;\n"
    "void main(){ fragColor = vec4(vColor, 1.0); }\n";

static const char* kQuadVS =
    PYR3D_GLSL_HEADER
    "layout(location=0) in vec2 aPos;\n"
    "layout(location=1) in vec2 aUv;\n"
    "uniform mat4 uMvp;\n"
    "out vec2 vUv;\n"
    "void main(){ vUv = aUv; gl_Position = uMvp * vec4(aPos, 0.0, 1.0); }\n";

static const char* kQuadFS =
    PYR3D_GLSL_HEADER
    PYR3D_GLSL_PRECISION
    "uniform vec4 uColor;\n"
    "out vec4 fragColor;\n"
    "void main(){ fragColor = uColor; }\n";

static const char* kTexFS =
    PYR3D_GLSL_HEADER
    PYR3D_GLSL_PRECISION
    "in vec2 vUv;\n"
    "uniform sampler2D uTex;\n"
    "uniform float uAlpha;\n"
    "out vec4 fragColor;\n"
    "void main(){ vec4 c = texture(uTex, vUv); fragColor = vec4(c.rgb, c.a * uAlpha); }\n";

// ---------------- 几何：单位立方体 ----------------
// 24 顶点（每面独立法线方向色彩），36 索引
const float kCubeVerts[] = {
    // +Z
    -0.5f,-0.5f, 0.5f, 1,0,0,   0.5f,-0.5f, 0.5f, 1,0,0,
     0.5f, 0.5f, 0.5f, 1,0,0,  -0.5f, 0.5f, 0.5f, 1,0,0,
    // -Z
     0.5f,-0.5f,-0.5f, 0,1,0,  -0.5f,-0.5f,-0.5f, 0,1,0,
    -0.5f, 0.5f,-0.5f, 0,1,0,   0.5f, 0.5f,-0.5f, 0,1,0,
    // +Y
    -0.5f, 0.5f, 0.5f, 0,0,1,   0.5f, 0.5f, 0.5f, 0,0,1,
     0.5f, 0.5f,-0.5f, 0,0,1,  -0.5f, 0.5f,-0.5f, 0,0,1,
    // -Y
    -0.5f,-0.5f,-0.5f, 1,1,0,   0.5f,-0.5f,-0.5f, 1,1,0,
     0.5f,-0.5f, 0.5f, 1,1,0,  -0.5f,-0.5f, 0.5f, 1,1,0,
    // +X
     0.5f,-0.5f, 0.5f, 1,0,1,   0.5f,-0.5f,-0.5f, 1,0,1,
     0.5f, 0.5f,-0.5f, 1,0,1,   0.5f, 0.5f, 0.5f, 1,0,1,
    // -X
    -0.5f,-0.5f,-0.5f, 0,1,1,  -0.5f,-0.5f, 0.5f, 0,1,1,
    -0.5f, 0.5f, 0.5f, 0,1,1,  -0.5f, 0.5f,-0.5f, 0,1,1,
};

const unsigned int kCubeIdx[] = {
     0, 1, 2,  0, 2, 3,  4, 5, 6,  4, 6, 7,
     8, 9,10,  8,10,11, 12,13,14, 12,14,15,
    16,17,18, 16,18,19, 20,21,22, 20,22,23,
};

// 2D 顶点：x, y, u, v
const float kQuadVerts[] = {
    0,0, 0,0,   1,0, 1,0,   1,1, 1,1,
    0,0, 0,0,   1,1, 1,1,   0,1, 0,1
};

bool buildCube() {
    glGenVertexArrays(1, &g.cubeVao);
    glGenBuffers(1, &g.cubeVbo);
    glGenBuffers(1, &g.cubeEbo);
    if (!g.cubeVao || !g.cubeVbo || !g.cubeEbo) return false;

    glBindVertexArray(g.cubeVao);
    glBindBuffer(GL_ARRAY_BUFFER, g.cubeVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kCubeVerts), kCubeVerts, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.cubeEbo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(kCubeIdx), kCubeIdx, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                          (void*)(3 * sizeof(float)));
    glBindVertexArray(0);
    return true;
}

bool buildQuad(bool withUv) {
    GLuint& vao = withUv ? g.texVao : g.quadVao;
    GLuint& vbo = withUv ? g.texVbo : g.quadVbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    if (!vao || !vbo) return false;

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kQuadVerts), kQuadVerts, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          (void*)(2 * sizeof(float)));
    glBindVertexArray(0);
    return true;
}

// 正交投影：屏幕像素坐标（原点左上、y 向下）→ NDC
void ortho(float l, float r, float b, float t, float n, float f, float* out) {
    memset(out, 0, 16 * sizeof(float));
    out[0]  = 2.0f / (r - l);
    out[5]  = 2.0f / (t - b);
    out[10] = -2.0f / (f - n);
    out[12] = -(r + l) / (r - l);
    out[13] = -(t + b) / (t - b);
    out[14] = -(f + n) / (f - n);
    out[15] = 1.0f;
}

// 2D 矩形顶点变换：屏幕像素 -> 裁剪空间（直接用 ortho 构造 mvp）
void makeQuadMvp(float x, float y, float w, float h, float* mvp) {
    float m[16] = { w, 0, 0, 0,   0, h, 0, 0,   0, 0, 1, 0,   x, y, 0, 1 };
    float orth[16];
    ortho(0.f, (float)g.w, (float)g.h, 0.f, -1.f, 1.f, orth);   // y 向下
    for (int c = 0; c < 4; ++c)
        for (int rr = 0; rr < 4; ++rr) {
            float s = 0.f;
            for (int k = 0; k < 4; ++k) s += orth[k * 4 + rr] * m[c * 4 + k];
            mvp[c * 4 + rr] = s;
        }
}

}  // namespace

// ---------------- 对外接口 ----------------
bool init(int width, int height) {
    g.w = width > 0 ? width : 1;
    g.h = height > 0 ? height : 1;

    if (!gladLoadGL()) {
        fprintf(stderr, "[PyRecT3D][gl] gladLoadGL 失败（%d 个入口），回落到软件光栅化\n",
                gladLoadedCount());
        g.ready = false;
        return false;
    }

    g.cubeProg = link(kCubeVS, kCubeFS, "cube");
    g.quadProg = link(kQuadVS, kQuadFS, "quad");
    g.texProg  = link(kQuadVS, kTexFS, "texture");
    if (!g.cubeProg || !g.quadProg || !g.texProg) { g.ready = false; return false; }

    g.cubeMvp   = glGetUniformLocation(g.cubeProg, "uMvp");
    g.cubeModel = glGetUniformLocation(g.cubeProg, "uModel");
    g.cubeWire  = glGetUniformLocation(g.cubeProg, "uWire");
    g.quadMvp   = glGetUniformLocation(g.quadProg, "uMvp");
    g.quadColor = glGetUniformLocation(g.quadProg, "uColor");
    g.texMvp    = glGetUniformLocation(g.texProg, "uMvp");
    g.texSampler = glGetUniformLocation(g.texProg, "uTex");
    g.texAlpha  = glGetUniformLocation(g.texProg, "uAlpha");

    if (!buildCube() || !buildQuad(false) || !buildQuad(true)) { g.ready = false; return false; }

    glViewport(0, 0, g.w, g.h);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    g.ready = true;
    return true;
}

void shutdown() {
    if (!g.ready && g.textures.empty()) return;
    for (auto& kv : g.textures) if (kv.second) glDeleteTextures(1, &kv.second);
    g.textures.clear();
    if (g.cubeVao)     { glDeleteVertexArrays(1, &g.cubeVao); g.cubeVao = 0; }
    if (g.cubeVbo)     { glDeleteBuffers(1, &g.cubeVbo); g.cubeVbo = 0; }
    if (g.cubeEbo)     { glDeleteBuffers(1, &g.cubeEbo); g.cubeEbo = 0; }
    if (g.quadVao)     { glDeleteVertexArrays(1, &g.quadVao); g.quadVao = 0; }
    if (g.quadVbo)     { glDeleteBuffers(1, &g.quadVbo); g.quadVbo = 0; }
    if (g.texVao)      { glDeleteVertexArrays(1, &g.texVao); g.texVao = 0; }
    if (g.texVbo)      { glDeleteBuffers(1, &g.texVbo); g.texVbo = 0; }
    if (g.cubeProg)    { glDeleteProgram(g.cubeProg); g.cubeProg = 0; }
    if (g.quadProg)    { glDeleteProgram(g.quadProg); g.quadProg = 0; }
    if (g.texProg)     { glDeleteProgram(g.texProg); g.texProg = 0; }
    g.ready = false;   // 幂等：重复调用安全
}

bool available() { return g.ready; }

void resize(int width, int height) {
    g.w = width > 0 ? width : 1;
    g.h = height > 0 ? height : 1;
    if (g.ready) glViewport(0, 0, g.w, g.h);
}

void beginFrame(float r, float gg, float b, float a) {
    if (!g.ready) return;
    glViewport(0, 0, g.w, g.h);
    glClearColor(r, gg, b, a);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

void endFrame() {
    if (!g.ready) return;
    glFlush();  // 交换缓冲由平台层（WGL / GLX / EGL）负责
}

void drawCube(const float* model4x4, const float* viewProj4x4, bool wireframe) {
    if (!g.ready || !g.cubeProg) return;

    float mvp[16];
    // mvp = viewProj * model（列主序）
    for (int c = 0; c < 4; ++c) {
        for (int r = 0; r < 4; ++r) {
            float s = 0.f;
            for (int k = 0; k < 4; ++k)
                s += viewProj4x4[k * 4 + r] * model4x4[c * 4 + k];
            mvp[c * 4 + r] = s;
        }
    }

    glUseProgram(g.cubeProg);
    glUniformMatrix4fv(g.cubeMvp, 1, GL_FALSE, mvp);
    if (g.cubeModel >= 0) glUniformMatrix4fv(g.cubeModel, 1, GL_FALSE, model4x4);

    if (wireframe && glad_glPolygonMode) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

    glBindVertexArray(g.cubeVao);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, (void*)0);
    glBindVertexArray(0);

    if (wireframe && glad_glPolygonMode) glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glUseProgram(0);
}

void drawScreenRect(float x, float y, float w, float h,
                    float r, float gg, float b, float a) {
    if (!g.ready || !g.quadProg) return;

    float mvp[16];
    makeQuadMvp(x, y, w, h, mvp);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glUseProgram(g.quadProg);
    glUniformMatrix4fv(g.quadMvp, 1, GL_FALSE, mvp);
    glUniform4f(g.quadColor, r, gg, b, a);

    glBindVertexArray(g.quadVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glUseProgram(0);

    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void drawTextureRect(float x, float y, float w, float h,
                     std::int64_t texId, float alpha) {
    if (!g.ready || !g.texProg) return;
    auto it = g.textures.find(texId);
    if (it == g.textures.end() || it->second == 0) return;

    float mvp[16];
    makeQuadMvp(x, y, w, h, mvp);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, it->second);
    glUseProgram(g.texProg);
    glUniformMatrix4fv(g.texMvp, 1, GL_FALSE, mvp);
    if (g.texSampler >= 0) glUniform1i(g.texSampler, 0);
    if (g.texAlpha >= 0)   glUniform1f(g.texAlpha, alpha);

    glBindVertexArray(g.texVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glUseProgram(0);
    glBindTexture(GL_TEXTURE_2D, 0);

    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

bool uploadTexture(std::int64_t id, int w, int h, const unsigned char* rgb) {
    if (!g.ready || w <= 0 || h <= 0 || !rgb) return false;
    GLuint tex = 0;
    auto it = g.textures.find(id);
    if (it != g.textures.end()) {
        tex = it->second;
    } else {
        glGenTextures(1, &tex);
        if (!tex) return false;
        g.textures[id] = tex;
    }
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void deleteTexture(std::int64_t id) {
    auto it = g.textures.find(id);
    if (it == g.textures.end()) return;
    if (it->second) glDeleteTextures(1, &it->second);
    g.textures.erase(it);
}

bool readPixels(int& w, int& h, std::vector<unsigned char>& rgb) {
    if (!g.ready || !glad_glReadPixels) return false;
    w = g.w; h = g.h;
    std::vector<unsigned char> rgba((size_t)w * h * 4, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    rgb.assign((size_t)w * h * 3, 0);
    for (int y = 0; y < h; ++y) {
        // glReadPixels 原点在左下：翻转行序到"从上到下"
        const unsigned char* src = &rgba[(size_t)(h - 1 - y) * w * 4];
        unsigned char* dst = &rgb[(size_t)y * w * 3];
        for (int x = 0; x < w; ++x) {
            dst[x * 3 + 0] = src[x * 4 + 0];
            dst[x * 3 + 1] = src[x * 4 + 1];
            dst[x * 3 + 2] = src[x * 4 + 2];
        }
    }
    return true;
}

std::string versionString() { return std::string(gladGetVersionString()); }
std::string rendererString() { return std::string(gladGetRendererString()); }

}  // namespace gl
}  // namespace pyrect3d

#else  // PYRECT3D_WITH_GL 未开启：提供空实现，保证链接不失败

namespace pyrect3d {
namespace gl {

bool init(int, int) { return false; }
void shutdown() {}
bool available() { return false; }
void beginFrame(float, float, float, float) {}
void endFrame() {}
void drawCube(const float*, const float*, bool) {}
void drawScreenRect(float, float, float, float, float, float, float, float) {}
void drawTextureRect(float, float, float, float, std::int64_t, float) {}
bool uploadTexture(std::int64_t, int, int, const unsigned char*) { return false; }
void deleteTexture(std::int64_t) {}
bool readPixels(int&, int&, std::vector<unsigned char>&) { return false; }
void resize(int, int) {}
std::string versionString() { return std::string("software-rasterizer"); }
std::string rendererString() { return std::string("builtin"); }

}  // namespace gl
}  // namespace pyrect3d

#endif
