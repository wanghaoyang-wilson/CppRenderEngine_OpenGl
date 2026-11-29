// ============================================================
//  PyRecT3D — src/media/video_pack.cpp
//  私有包 / 帧目录加载 + 缓存生命周期实现（占位骨架）
// ============================================================
#include <PyRecT3D/video_pack.h>
#include <algorithm>
#include <cstring>
#include <mutex>
#include <unordered_map>

namespace pyrect3d {

static bool endsWith(const std::string& s, const std::string& suffix) {
    if (s.size() < suffix.size()) return false;
    return s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

// ---------- VideoPackLoader ----------
struct VideoPackLoader::Impl {
    std::vector<std::uint8_t> lastFrame;
    std::uint64_t lastHash = 0;
};

VideoPackLoader::VideoPackLoader() : impl_(new Impl()) {}
VideoPackLoader::~VideoPackLoader() { delete impl_; }

VideoSourceKind VideoPackLoader::classify(const std::string& path) const {
    if (endsWith(path, ".pr3dvid")) return VideoSourceKind::PrivatePack;
    // 目录判定接入点：按平台 API 判断路径是否为目录。
    return VideoSourceKind::RawFile;
}

bool VideoPackLoader::loadPrivatePack(const std::string& path, VideoPackInfo& out) {
    // 接入点：读取私有包头（宽/高/帧数/fps/版本），校验版本魔数，
    // 随后解压帧数据块到内存缓冲；帧数据交由帧缓冲池排队上传。
    (void)path;
    out = VideoPackInfo{};
    return false;
}

bool VideoPackLoader::loadFrameDirectory(const std::string& dir, VideoPackInfo& out) {
    // 接入点：扫描目录内逐帧缓冲文件，按序号排序直接入帧缓冲；不解压。
    (void)dir;
    out = VideoPackInfo{};
    return false;
}

bool VideoPackLoader::frameUnchanged(const std::uint8_t* frame, std::size_t bytes) {
    if (!frame || bytes == 0) return false;
    // 简单哈希接入点：生产可换 XXHash / CRC；这里做占位对比。
    std::uint64_t h = 1469598103934665603ull;
    for (std::size_t i = 0; i < bytes; ++i) {
        h ^= frame[i];
        h *= 1099511628211ull;
    }
    bool same = (h == impl_->lastHash) && (impl_->lastFrame.size() == bytes)
              && std::memcmp(impl_->lastFrame.data(), frame, bytes) == 0;
    impl_->lastHash = h;
    impl_->lastFrame.assign(frame, frame + bytes);
    return same;
}

// ---------- VideoCacheManager ----------
struct VideoCacheManager::Impl {
    std::mutex mtx;
    std::unordered_map<std::string, CacheEntry> entries;
};

VideoCacheManager::VideoCacheManager() : impl_(new Impl()) {}
VideoCacheManager::~VideoCacheManager() { delete impl_; }

VideoCacheManager& VideoCacheManager::instance() {
    static VideoCacheManager s;
    return s;
}

void VideoCacheManager::registerCache(const CacheEntry& entry) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    impl_->entries[entry.key] = entry;
}

void VideoCacheManager::clearDynamic() {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    for (auto it = impl_->entries.begin(); it != impl_->entries.end();) {
        if (it->second.type == CacheType::Dynamic && !it->second.locked) {
            // 接入点：删除对应缓存文件/目录。
            it = impl_->entries.erase(it);
        } else {
            ++it;
        }
    }
}

void VideoCacheManager::clearAll() {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    impl_->entries.clear();
}

void VideoCacheManager::lockCache(const std::string& key, bool locked) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    auto it = impl_->entries.find(key);
    if (it != impl_->entries.end()) it->second.locked = locked;
}

std::size_t VideoCacheManager::staticCount() const {
    std::lock_guard<std::mutex> lk(const_cast<Impl*>(impl_)->mtx);
    std::size_t n = 0;
    for (auto& kv : impl_->entries) if (kv.second.type == CacheType::Static) ++n;
    return n;
}

std::size_t VideoCacheManager::dynamicCount() const {
    std::lock_guard<std::mutex> lk(const_cast<Impl*>(impl_)->mtx);
    std::size_t n = 0;
    for (auto& kv : impl_->entries) if (kv.second.type == CacheType::Dynamic) ++n;
    return n;
}

} // namespace pyrect3d
