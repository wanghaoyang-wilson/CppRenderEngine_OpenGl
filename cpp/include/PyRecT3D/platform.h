// ============================================================
//  PyRecT3D/platform.h — 平台能力查询 / 桌面合成（DWM）导出接口
//
//  把平台相关但不属于渲染核心的能力集中导出：
//    - 后端/平台名称
//    - DWM（Windows Desktop Window Manager）合成状态、垂直同步对齐、
//      暗色标题栏、毛玻璃（Win7 Aero / Win10 均可调用，内部动态加载 dwmapi.dll）
//    - 屏幕刷新率（用于帧率上限）
//  非 Windows 平台（Linux / Android / Web）上 DWM 相关函数返回 false / 空操作，
//  保证同一份调用代码可跨平台编译。
// ============================================================
#pragma once
#include "export.h"
#include <cstdint>
#include <string>

namespace pyrect3d {

class PYRECT3D_API Platform {
public:
    // 平台标识："windows" / "linux" / "android" / "web"
    static const char* name();

    // 编译期使用的 GL 后端描述
    static std::string glBackendDescription();

    // ---- DWM（Desktop Window Manager）----
    // 桌面合成是否启用（Win7 Aero / Win8+ 默认开启）
    static bool dwmCompositionEnabled();

    // 等待 DWM 完成一次合成（垂直同步节拍）；非 Windows 返回 false
    static bool dwmFlush();

    // 切换窗口暗色标题栏（Win10 1809+ 的 DWMWA_USE_IMMERSIVE_DARK_MODE）
    static bool dwmSetDarkTitleBar(void* nativeWindow, bool dark);

    // 开启/关闭窗口毛玻璃（Win7 Aero 的 DwmEnableBlurBehindWindow）
    static bool dwmEnableBlurBehind(void* nativeWindow, bool enable);

    // 主显示器刷新率（Hz），取不到时返回 60
    static int screenRefreshRate();
};

} // namespace pyrect3d
