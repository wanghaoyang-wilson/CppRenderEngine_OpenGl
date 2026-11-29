# Video Pack（私有视频包 / 帧目录 / 缓存生命周期）

v0.3 媒体通路：把沉重的实时解码压力尽量留在开发期离线预处理，运行端按平台能力选「外挂」通路。

## 两种免二次转换的加载源

### 1. 私有包 `.pr3dvid`（pyrct3d video pack）

编译期离线拆帧并打包；`play_video()` 识别后缀后直接解压载入内存，**不再跑实时抽帧管线**。

### 2. 帧目录

`set_path_to_video(dir)` 指定目录，目录内即逐帧帧缓冲，直接读取，**连解压都跳过**。

## 缓存类型

| 类型 | 说明 | 清理策略 |
|------|------|----------|
| Static | 预编译解压产物，常驻缓存，**不回压打包** | 版本哈希不符才重解压；不主动清理 |
| Dynamic | FFmpeg 实时抽帧临时缓存 | 按需清理；玩家可点名 `lockCache` 锁定保留 |

## 帧去重

新帧与上一帧像素哈希一致则跳过 GPU 纹理上传，仅推进时间戳。

## 跨平台媒体策略

| 平台 | 视频 | 音频 |
|------|------|------|
| Windows / Linux | 原生通路；可选外置 FFmpeg 子进程抽帧；也吃 `.pr3dvid` | 原生音频栈 |
| WASM | HTML `<video>` | JS / HTML Audio |
| Android | WebView 外挂播放 | WebView 媒体栈 |

## 生命周期边界

- **桌面端（Win/Linux）**：`VideoCacheManager` 精细管控静态 / 动态缓存；程序正常退出不清扫全部缓存。
- **移动端 / WASM**：不做复杂清理，进程被杀由系统自动回收。

## 缓存接口

```cpp
VideoCacheManager::instance().registerCache(entry);
VideoCacheManager::instance().clearDynamic();   // 清未锁定动态缓存
VideoCacheManager::instance().lockCache(key, true);
```

---
返回 [[Home]] · 现有播放器见 [[API Reference]]
