// ============================================================
//  PyRecT3D/font.h — 文本光栅化 / 自定义字体（契约层，仅声明）
//
//  规则：
//  - 引擎内置一份默认字体作为兜底；字体加载失败静默回退，不崩溃。
//  - 支持 TTF / TTC 及后端可光栅化的其它文本字体格式；TTC 需指定子字体序号。
//  - 字体资源带引用计数：父资源须等全部子依赖计数归零才允许销毁
//    （与引擎资源层级销毁规则一致）；默认字体不可卸载。
//  - 字形按 (字体, 字号, 字符码) 缓存，避免每帧重复光栅化。
//  - CSS 子集加载器通过 fontAlias 反查 FontAsset。
// ============================================================
#pragma once
#include "export.h"
#include <cstdint>
#include <string>
#include <vector>

namespace pyrect3d {

enum class PYRECT3D_API FontFormat : std::int32_t {
    Unknown = 0,
    TTF     = 1,
    TTC     = 2,
};

// ---------- 字体加载描述 ----------
struct PYRECT3D_API FontDesc {
    std::string path;              // 字体文件路径
    std::string alias;             // 注册别名（CSS font-family 用）
    int   collectionIndex = 0;     // TTC 子字体序号
    float size = 16.f;             // 基准字号
    bool  bold = false;
    bool  italic = false;
};

// ---------- 单个字体资源 ----------
class PYRECT3D_API FontAsset {
public:
    const std::string& alias() const;
    const std::string& family() const;
    FontFormat format() const;
    int  collectionIndex() const;

    int  refCount() const;
    void addRef();
    void release();

    bool valid() const;
    // 后端光栅化句柄（不对外暴露内部结构）
    void* handle() const;

private:
    friend class FontManager;
    FontAsset() = default;
    struct Impl;
    Impl* impl_;
};

// ---------- 字形缓存项（占位位图句柄） ----------
struct PYRECT3D_API GlyphCacheEntry {
    std::uint64_t fontId = 0;
    float size = 0.f;
    std::uint32_t codepoint = 0;
    int  width = 0, height = 0;
    void* bitmap = nullptr;
};

// ============================================================
//  字体管理器（进程唯一）
// ============================================================
class PYRECT3D_API FontManager {
public:
    static FontManager& instance();

    // 加载字体并注册别名；失败返回 nullptr（调用方回退 defaultFont()）。
    FontAsset* loadFont(const FontDesc& desc);

    // 按别名查找；未命中返回 nullptr。
    FontAsset* find(const std::string& alias);

    // 内置默认兜底字体（不可卸载）。
    FontAsset* defaultFont();

    // 每帧/周期性调用：卸载引用计数归零且非默认字体的资源。
    void tickUnload();

    std::size_t fontCount() const;

private:
    FontManager();
    ~FontManager();
    struct Impl;
    Impl* impl_;
};

} // namespace pyrect3d
