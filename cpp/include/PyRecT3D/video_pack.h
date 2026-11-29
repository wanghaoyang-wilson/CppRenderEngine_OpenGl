// ============================================================
//  PyRecT3D/video_pack.h — 私有视频包 / 帧目录源 / 缓存生命周期（契约层）
//
//  两种免二次转换的加载路径：
//  1. 私有包 .pr3dvid（pyrct3d video pack）：编译期已离线拆帧并打包，
//     play_video() 识别后缀后直接解压载入内存，不再跑实时抽帧管线。
//  2. 帧目录：set_path_to_video(dir) 指定的目录内即逐帧帧缓冲，
//     直接读取，连解压都跳过。
//
//  缓存类型：
//  - Static：预编译解压产物，常驻缓存，不回压打包；版本哈希不符才重解压。
//  - Dynamic：FFmpeg 实时抽帧临时缓存，按需清理；玩家可点名锁定保留。
//
//  帧去重：新帧与上一帧像素哈希一致则跳过 GPU 纹理上传，仅推进时间戳。
//
//  生命周期边界：桌面端（Win/Linux）精细管控；移动端/ WASM 交系统回收。
// ============================================================
#pragma once
#include "export.h"
#include <cstdint>
#include <string>
#include <vector>

namespace pyrect3d {

// 视频源类型
enum class PYRECT3D_API VideoSourceKind : std::int32_t {
    RawFile        = 0,  // 原始视频文件（走实时解码通路）
    PrivatePack    = 1,  // .pr3dvid 私有包
    FrameDirectory = 2,  // 现成帧缓冲目录
};

// 缓存类型
enum class PYRECT3D_API CacheType : std::int32_t {
    Static  = 0,
    Dynamic = 1,
};

// 私有包索引头信息
struct PYRECT3D_API VideoPackInfo {
    int   width = 0;
    int   height = 0;
    std::uint64_t frameCount = 0;
    float fps = 30.f;
    std::uint64_t version = 0;
    CacheType cacheType = CacheType::Static;
};

// 缓存登记项
struct PYRECT3D_API CacheEntry {
    std::string key;
    CacheType type = CacheType::Dynamic;
    std::string cachePath;
    std::uint64_t lastAccess = 0;
    bool locked = false;  // 玩家点名保留，清理时跳过
};

// ---------- 私有包 / 帧目录加载器 ----------
class PYRECT3D_API VideoPackLoader {
public:
    // 识别路径类型：.pr3dvid → PrivatePack；目录 → FrameDirectory；否则 RawFile。
    VideoSourceKind classify(const std::string& path) const;

    // 加载私有包：读索引头，解压帧数据到内存。返回是否成功。
    bool loadPrivatePack(const std::string& path, VideoPackInfo& out);

    // 加载帧目录：直接读现成帧缓冲，不解压。返回是否成功。
    bool loadFrameDirectory(const std::string& dir, VideoPackInfo& out);

    // 帧哈希去重：与上一帧像素一致返回 true（应跳过上传）。
    bool frameUnchanged(const std::uint8_t* frame, std::size_t bytes);

private:
    struct Impl;
    Impl* impl_;
};

// ============================================================
//  桌面端缓存生命周期管理器（进程唯一）
// ============================================================
class PYRECT3D_API VideoCacheManager {
public:
    static VideoCacheManager& instance();

    void registerCache(const CacheEntry& entry);

    // 清理未锁定的动态临时缓存；静态缓存不动。
    void clearDynamic();
    // 清空全部缓存（含静态）。
    void clearAll();

    // 锁定 / 解锁某个缓存键；锁定后动态清理跳过它。
    void lockCache(const std::string& key, bool locked);

    std::size_t staticCount() const;
    std::size_t dynamicCount() const;

private:
    VideoCacheManager();
    ~VideoCacheManager();
    struct Impl;
    Impl* impl_;
};

} // namespace pyrect3d
