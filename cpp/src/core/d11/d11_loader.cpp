// ============================================================
//  PyRecT3D — src/core/d11/d11_loader.cpp
//  D11 外部插件加载器实现（占位骨架）
//
//  平台接入点：
//  - Windows：LoadLibraryA/W → GetProcAddress → FreeLibrary
//  - Linux：dlopen → dlsym → dlclose
//  取得锚点 D11_GetExportTable 后校验魔数/版本，再遍历导出项建表。
// ============================================================
#include <PyRecT3D/d11.h>
#include <mutex>
#include <unordered_map>

namespace pyrect3d {

struct D11Plugin::Impl {
    std::mutex mtx;
    void* library = nullptr;            // 平台动态库句柄
    std::string path;
    bool valid = false;
    std::unordered_map<std::string, void*> exports;
};

D11Plugin::D11Plugin() : impl_(new Impl()) {}
D11Plugin::~D11Plugin() { unload(); delete impl_; }

bool D11Plugin::load(const std::string& path) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    impl_->path = path;
    // 平台接入点：
    //   HMODULE h = LoadLibraryA(path.c_str());   // Win
    //   void* h = dlopen(path.c_str(), RTLD_NOW); // Linux
    // 取锚点：auto getTable = (const D11ExportTable*(*)()) GetProcAddress(h, "D11_GetExportTable");
    // 校验 getTable->header.magic == D11_MAGIC 且 version == D11_VERSION；
    // 遍历 entries 填入 impl_->exports。
    impl_->valid = false;
    return false;
}

void D11Plugin::unload() {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    // 平台接入点：FreeLibrary / dlclose，释放句柄并清空导出表。
    impl_->exports.clear();
    impl_->library = nullptr;
    impl_->valid = false;
}

bool D11Plugin::valid() const { return impl_->valid; }

void* D11Plugin::resolve(const std::string& name) const {
    auto it = impl_->exports.find(name);
    return it == impl_->exports.end() ? nullptr : it->second;
}

const std::string& D11Plugin::path() const { return impl_->path; }

} // namespace pyrect3d
