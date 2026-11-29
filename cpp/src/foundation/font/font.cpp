// ============================================================
//  PyRecT3D — src/foundation/font/font.cpp
//  字体资源管理实现（占位光栅化后端）
//
//  光栅化接入点：在此文件内对接 FreeType / 平台字体后端，
//  由 FontAsset::handle() 持有后端面句柄；字形缓存按
//  (fontId, size, codepoint) 复用已栅格化位图。
// ============================================================
#include <PyRecT3D/font.h>
#include <atomic>
#include <mutex>
#include <unordered_map>

namespace pyrect3d {
namespace {
std::atomic<std::uint64_t> g_fontSerial{1};
}

struct FontAsset::Impl {
    std::uint64_t id = 0;
    std::string alias;
    std::string family;
    FontFormat format = FontFormat::Unknown;
    int collectionIndex = 0;
    std::atomic<int> refs{0};
    bool valid = false;
    void* handle = nullptr;
};

const std::string& FontAsset::alias() const { return impl_->alias; }
const std::string& FontAsset::family() const { return impl_->family; }
FontFormat FontAsset::format() const { return impl_->format; }
int FontAsset::collectionIndex() const { return impl_->collectionIndex; }
int FontAsset::refCount() const { return impl_->refs.load(); }
void FontAsset::addRef() { impl_->refs.fetch_add(1); }
void FontAsset::release() {
    if (impl_->refs.load() > 0) impl_->refs.fetch_sub(1);
}
bool FontAsset::valid() const { return impl_->valid; }
void* FontAsset::handle() const { return impl_->handle; }

// ============================================================
//  FontManager
// ============================================================
struct FontManager::Impl {
    std::mutex mtx;
    std::unordered_map<std::string, FontAsset*> fonts;
    FontAsset* defaultFont = nullptr;
    std::unordered_map<std::uint64_t, GlyphCacheEntry> glyphCache;
};

FontManager::FontManager() : impl_(new Impl()) {
    // 内置默认字体占位（兜底，不可卸载）。
    impl_->defaultFont = new FontAsset();
    impl_->defaultFont->impl_ = new FontAsset::Impl();
    impl_->defaultFont->impl_->alias = "default";
    impl_->defaultFont->impl_->family = "BuiltinDefault";
    impl_->defaultFont->impl_->valid = true;
    impl_->defaultFont->addRef();
    fonts().clear();
}

FontManager::~FontManager() {
    for (auto& kv : impl_->fonts) delete kv.second;
    delete impl_->defaultFont;
    delete impl_;
}

FontManager& FontManager::instance() {
    static FontManager s;
    return s;
}

std::unordered_map<std::string, FontAsset*>& FontManager::fonts() { return impl_->fonts; }

static FontFormat detectFormat(const std::string& path) {
    auto pos = path.find_last_of('.');
    if (pos == std::string::npos) return FontFormat::Unknown;
    std::string ext = path.substr(pos);
    for (auto& c : ext) c = (char)tolower(c);
    if (ext == ".ttf") return FontFormat::TTF;
    if (ext == ".ttc") return FontFormat::TTC;
    return FontFormat::Unknown;
}

FontAsset* FontManager::loadFont(const FontDesc& desc) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    if (!desc.alias.empty()) {
        auto it = impl_->fonts.find(desc.alias);
        if (it != impl_->fonts.end()) { it->second->addRef(); return it->second; }
    }

    auto* asset = new FontAsset();
    asset->impl_ = new FontAsset::Impl();
    asset->impl_->id = g_fontSerial.fetch_add(1);
    asset->impl_->alias = desc.alias;
    asset->impl_->collectionIndex = desc.collectionIndex;
    asset->impl_->format = detectFormat(desc.path);
    // 后端接入点：加载 path（TTC 用 collectionIndex 选子字体），
    // 成功则置 valid = true 并填 handle；失败保持 valid = false。
    asset->impl_->valid = true;
    asset->addRef();

    if (!desc.alias.empty()) impl_->fonts[desc.alias] = asset;
    return asset;
}

FontAsset* FontManager::find(const std::string& alias) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    auto it = impl_->fonts.find(alias);
    return it == impl_->fonts.end() ? nullptr : it->second;
}

FontAsset* FontManager::defaultFont() {
    return impl_->defaultFont;
}

void FontManager::tickUnload() {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    // 引用计数归零且非默认字体才可卸载；父资源子依赖未清零不删。
    for (auto it = impl_->fonts.begin(); it != impl_->fonts.end();) {
        if (it->second->refCount() <= 0) {
            delete it->second;
            it = impl_->fonts.erase(it);
        } else {
            ++it;
        }
    }
}

std::size_t FontManager::fontCount() const {
    std::lock_guard<std::mutex> lk(const_cast<Impl*>(impl_)->mtx);
    return impl_->fonts.size();
}

} // namespace pyrect3d
