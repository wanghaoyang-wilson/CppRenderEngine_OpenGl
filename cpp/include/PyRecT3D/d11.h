// ============================================================
//  PyRecT3D/d11.h — D11 外部插件层（契约层，仅声明）
//
//  背景：旧 D2L 为空实现；旧内部头若被外部直接包含会直达内核深处，
//  破坏封装且无法热重载。D11 是单独给外部插件用的隔离层：
//  插件只通过 D11 导出表与内核交互，内部结构不外露。
//
//  ABI 契约：
//  - 导出表带版本魔数；加载首步校验魔数与版本，不符拒绝加载。
//  - 字段顺序/名字/签名一旦锁定版本不可乱改；大改必须升级版本号。
//  - 插件导出固定锚点 D11_GetExportTable，符号名永不更改。
//
//  加载链路（主程序侧）：
//    加载 DLL/SO → 取锚点 D11_GetExportTable → 校验魔数/版本
//    → 遍历导出项取函数指针 → 映射为对外可调接口。
// ============================================================
#pragma once
#include "export.h"
#include <cstdint>
#include <string>

namespace pyrect3d {

// D11 导出表魔数（ABI 校验）
constexpr std::uint32_t D11_MAGIC   = 0x44313142u;  // 'D11B'
constexpr std::uint32_t D11_VERSION = 1u;

// ---------- 导出表头 ----------
struct PYRECT3D_API D11ExportHeader {
    std::uint32_t magic = D11_MAGIC;
    std::uint32_t version = D11_VERSION;
    std::uint32_t entryCount = 0;
};

// ---------- 单个导出项 ----------
struct PYRECT3D_API D11ExportEntry {
    const char* name = nullptr;   // 函数名
    void* function = nullptr;    // 函数指针
};

// ---------- 导出表 ----------
struct PYRECT3D_API D11ExportTable {
    D11ExportHeader header;
    D11ExportEntry* entries = nullptr;
};

// 固定锚点符号（插件侧导出，加载器侧查找）。符号名永不更改。
extern "C" {
PYRECT3D_API const D11ExportTable* D11_GetExportTable();
}

// ============================================================
//  插件加载器（主程序侧）
// ============================================================
class PYRECT3D_API D11Plugin {
public:
    D11Plugin();
    ~D11Plugin();

    // 加载插件二进制；校验魔数/版本通过后建立函数指针映射。
    bool load(const std::string& path);
    void unload();
    bool valid() const;

    // 按名取原始函数指针；未命中返回 nullptr。
    void* resolve(const std::string& name) const;

    // 类型安全解析：把函数指针写入 out，成功返回 true。
    template <class F>
    bool resolveTyped(const std::string& name, F*& out) {
        void* p = resolve(name);
        out = reinterpret_cast<F*>(p);
        return p != nullptr;
    }

    const std::string& path() const;

private:
    struct Impl;
    Impl* impl_;
};

} // namespace pyrect3d
