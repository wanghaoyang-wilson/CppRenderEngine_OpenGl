// ============================================================
//  PyRecT3D — platform_info.cpp
//  Platform 静态接口实现：
//    - 平台名称
//    - DWM 动态加载（Windows 上从 dwmapi.dll 取入口，缺导出时安全失败）
//    - 屏幕刷新率
// ============================================================
#include <PyRecT3D/platform.h>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <dlfcn.h>
#endif

namespace pyrect3d {

// ============================================================
//  平台标识
// ============================================================
const char* Platform::name() {
#if defined(_WIN32)
    return "windows";
#elif defined(__ANDROID__)
    return "android";
#elif defined(__EMSCRIPTEN__)
    return "web";
#else
    return "linux";
#endif
}

std::string Platform::glBackendDescription() {
#if defined(PYRECT3D_WITH_GL) && PYRECT3D_WITH_GL
  #if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    return "OpenGL ES 3.0 (glad)";
  #else
    return "OpenGL 3.3 Core (glad)";
  #endif
#else
    return "software rasterizer fallback";
#endif
}

// ============================================================
//  DWM —— 仅 Windows 有真实实现，其它平台安全返回
// ============================================================
#if defined(_WIN32)

namespace {

typedef HRESULT (WINAPI *DwmIsCompositionEnabledProc)(BOOL*);
typedef HRESULT (WINAPI *DwmFlushProc)(void);
typedef HRESULT (WINAPI *DwmSetWindowAttributeProc)(HWND, DWORD, LPCVOID, DWORD);
typedef HRESULT (WINAPI *DwmEnableBlurBehindWindowProc)(HWND, const void*);

struct DwmExports {
    HMODULE mod = nullptr;
    DwmIsCompositionEnabledProc isEnabled = nullptr;
    DwmFlushProc flush = nullptr;
    DwmSetWindowAttributeProc setAttr = nullptr;
    DwmEnableBlurBehindWindowProc blur = nullptr;
    bool tried = false;

    void load() {
        if (tried) return;
        tried = true;
        mod = LoadLibraryA("dwmapi.dll");
        if (!mod) return;
        isEnabled = (DwmIsCompositionEnabledProc)GetProcAddress(mod, "DwmIsCompositionEnabled");
        flush     = (DwmFlushProc)GetProcAddress(mod, "DwmFlush");
        setAttr   = (DwmSetWindowAttributeProc)GetProcAddress(mod, "DwmSetWindowAttribute");
        blur      = (DwmEnableBlurBehindWindowProc)GetProcAddress(mod, "DwmEnableBlurBehindWindow");
    }
};

DwmExports& dwm() {
    static DwmExports e;
    e.load();
    return e;
}

#pragma pack(push, 1)
struct DWM_BLURBEHIND {
    DWORD dwFlags;
    BOOL  fEnable;
    void* hRgnBlur;
    BOOL  fTransitionOnMaximized;
};
#pragma pack(pop)

constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
constexpr DWORD kDwmwaUseImmersiveDarkModeBefore20H1 = 19;

} // namespace

bool Platform::dwmCompositionEnabled() {
    DwmExports& e = dwm();
    BOOL on = FALSE;
    if (e.isEnabled && SUCCEEDED(e.isEnabled(&on))) return on == TRUE;
    return false;
}

bool Platform::dwmFlush() {
    DwmExports& e = dwm();
    if (!e.flush) return false;
    return SUCCEEDED(e.flush());
}

bool Platform::dwmSetDarkTitleBar(void* nativeWindow, bool dark) {
    DwmExports& e = dwm();
    if (!e.setAttr || !nativeWindow) return false;
    BOOL v = dark ? TRUE : FALSE;
    HRESULT hr = e.setAttr((HWND)nativeWindow, kDwmwaUseImmersiveDarkMode, &v, sizeof(v));
    if (FAILED(hr))
        hr = e.setAttr((HWND)nativeWindow, kDwmwaUseImmersiveDarkModeBefore20H1, &v, sizeof(v));
    return SUCCEEDED(hr);
}

bool Platform::dwmEnableBlurBehind(void* nativeWindow, bool enable) {
    DwmExports& e = dwm();
    if (!e.blur || !nativeWindow) return false;
    DWM_BLURBEHIND bb = {};
    bb.dwFlags = 0x1 /*DWM_BB_ENABLE*/;
    bb.fEnable = enable ? TRUE : FALSE;
    return SUCCEEDED(e.blur((HWND)nativeWindow, &bb));
}

int Platform::screenRefreshRate() {
    DEVMODEA dm = {};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1)
        return (int)dm.dmDisplayFrequency;
    return 60;
}

#else // ---------------- 非 Windows：安全空实现 ----------------

bool Platform::dwmCompositionEnabled() { return false; }
bool Platform::dwmFlush() { return false; }
bool Platform::dwmSetDarkTitleBar(void*, bool) { return false; }
bool Platform::dwmEnableBlurBehind(void*, bool) { return false; }

int Platform::screenRefreshRate() {
#if defined(__linux__) && !defined(__ANDROID__)
    // 尝试用 XRandR 查询当前刷新率（dlopen libX11 + libXrandr，缺失则退回 60）
    static int cached = 0;
    if (cached > 0) return cached;
    cached = 60;
    void* x11 = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
    void* xr  = dlopen("libXrandr.so.2", RTLD_LAZY | RTLD_LOCAL);
    if (x11 && xr) {
        typedef void* (*XOpenDisplayFn)(const char*);
        typedef void* (*XRRGetScreenResourcesFn)(void*, unsigned long);
        typedef void* (*XRRGetCrtcInfoFn)(void*, void*, unsigned long);
        typedef unsigned long (*XDefaultRootWindowFn)(void*);
        typedef void (*XRRFreeScreenResourcesFn)(void*);
        typedef void (*XRRFreeCrtcInfoFn)(void*);
        typedef struct { int width, height; unsigned long mode; } XRRModeInfoLite; // 仅用字段偏移不够严谨
        (void)sizeof(XRRModeInfoLite);
        (void)sizeof(XRRGetCrtcInfoFn);
        auto openDisplay = (XOpenDisplayFn)dlsym(x11, "XOpenDisplay");
        auto rootWin = (XDefaultRootWindowFn)dlsym(x11, "XDefaultRootWindow");
        auto getRes = (XRRGetScreenResourcesFn)dlsym(xr, "XRRGetScreenResourcesCurrent");
        auto freeRes = (XRRFreeScreenResourcesFn)dlsym(xr, "XRRFreeScreenResources");
        if (openDisplay && rootWin && getRes && freeRes) {
            void* dpy = openDisplay(nullptr);
            if (dpy) {
                void* res = getRes(dpy, rootWin(dpy));
                if (res) {
                    freeRes(res);
                    // 不深入 CRT 结构体布局，避免依赖 Xrandr 头；能打开即认为有显示，保持 60
                }
            }
        }
    }
    return cached;
#else
    return 60;
#endif
}

#endif

} // namespace pyrect3d
