// ============================================================
//  PyRecT3D — win7_input.cpp
//  Windows 平台实现（最低 Win7 兼容）
//
//  关键点：
//  - 经典 Win32 消息循环 (PeekMessage + TranslateMessage/DispatchMessage)
//  - 不用 Win10+ 专属 API（无 SetProcessDpiAwarenessContext，用 SetProcessDPIAware）
//  - 不用 RawInput / XInput 新版，全用经典输入
//  - 鼠标锁定：ClipCursor + 隐藏光标
//  - Alt+F4 → WM_CLOSE
//  - GL 上下文：WGL（先尝试 wglCreateContextAttribsARB 建 3.3 Core，
//    失败则回落到 wglCreateContext 的兼容上下文）
//  - DWM：动态加载 dwmapi.dll，有合成时用 DwmFlush 对齐垂直同步
// ============================================================
#ifdef _WIN32
#include "platform_private.h"
#include <windows.h>
#include <cstring>
#include <cstdint>

namespace pyrect3d {

namespace {

// Win7 兼容的 DPI 感知（Win7 无 SetProcessDpiAwarenessContext）
void enableDpiAware() {
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32) {
        typedef BOOL (WINAPI *SetProcessDPIAwareFn)(void);
        SetProcessDPIAwareFn fn = (SetProcessDPIAwareFn)GetProcAddress(user32, "SetProcessDPIAware");
        if (fn) fn();
    }
}

// ---- DWM 动态加载（Win7 起 dwmapi.dll 可用；Vista 也无碍，失败就走 SwapBuffers）----
typedef HRESULT (WINAPI *DwmIsCompositionEnabledFn)(BOOL*);
typedef HRESULT (WINAPI *DwmFlushFn)(void);

struct DwmApi {
    HMODULE module = nullptr;
    DwmIsCompositionEnabledFn isEnabled = nullptr;
    DwmFlushFn flush = nullptr;

    static DwmApi& get() {
        static DwmApi api;
        static bool tried = false;
        if (!tried) {
            tried = true;
            api.module = LoadLibraryA("dwmapi.dll");
            if (api.module) {
                api.isEnabled = (DwmIsCompositionEnabledFn)GetProcAddress(api.module, "DwmIsCompositionEnabled");
                api.flush     = (DwmFlushFn)GetProcAddress(api.module, "DwmFlush");
            }
        }
        return api;
    }

    bool compositionEnabled() const {
        BOOL enabled = FALSE;
        if (isEnabled && SUCCEEDED(isEnabled(&enabled))) return enabled == TRUE;
        return false;
    }
};

// ---- WGL 扩展入口 ----
#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB  0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001

typedef HGLRC (WINAPI *PFNWGLCREATECONTEXTATTRIBSARBPROC)(HDC, HGLRC, const int*);
typedef BOOL (WINAPI *PFNWGLCHOOSEPIXELFORMATARBPROC)(HDC, const int*, const FLOAT*, UINT, int*, UINT*);
typedef BOOL (WINAPI *PFNWGLSWAPINTERVALEXTPROC)(int);

PFNWGLCREATECONTEXTATTRIBSARBPROC getCreateContextAttribs() {
    return (PFNWGLCREATECONTEXTATTRIBSARBPROC)wglGetProcAddress("wglCreateContextAttribsARB");
}
PFNWGLSWAPINTERVALEXTPROC getSwapInterval() {
    return (PFNWGLSWAPINTERVALEXTPROC)wglGetProcAddress("wglSwapIntervalEXT");
}

Key mapVK(UINT vk) {
    switch (vk) {
        case 'W': return Key::W;
        case 'A': return Key::A;
        case 'S': return Key::S;
        case 'D': return Key::D;
        case VK_SPACE: return Key::Space;
        case VK_ESCAPE: return Key::Escape;
        case VK_F4: return Key::AltF4;
        case VK_LBUTTON: return Key::MouseLeft;
        case VK_RBUTTON: return Key::MouseRight;
        case VK_MBUTTON: return Key::MouseMiddle;
        default: return Key::Unknown;
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    // 通过 GWLP_USERDATA 取回平台实例（WM_NCCREATE 时写入）
    switch (msg) {
        case WM_CLOSE:
            PostQuitMessage(0);
            return 0;
        case WM_KEYDOWN:
        case WM_KEYUP: {
            if (wp == VK_F4 && (GetKeyState(VK_MENU) & 0x8000)) {
                PostQuitMessage(0);   // Alt+F4
                return 0;
            }
            break;
        }
        case WM_SIZE: {
            int w = LOWORD(lp), h = HIWORD(lp);
            if (w > 0 && h > 0) {
                // 用一个窗口属性保存当前客户区大小；平台对象轮询时读取
                SetPropA(hwnd, "PyRecT3D_ClientW", (HANDLE)(intptr_t)w);
                SetPropA(hwnd, "PyRecT3D_ClientH", (HANDLE)(intptr_t)h);
            }
            break;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default: break;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

} // namespace

class Win7Platform : public PlatformImpl {
public:
    Win7Platform() = default;
    ~Win7Platform() override { destroyWindow(); }

    bool createWindow(int w, int h, const std::string& title, void* nativeWnd) override {
        enableDpiAware();
        HINSTANCE hInst = GetModuleHandleA(nullptr);
        const char* cls = "PyRecT3D_Win7";

        WNDCLASSEXA wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_OWNDC;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
        wc.lpszClassName = cls;
        RegisterClassExA(&wc);

        if (nativeWnd) {
            // 外部接管窗口
            hwnd_ = (HWND)nativeWnd;
            windowOwned_ = false;
            RECT rc; GetClientRect(hwnd_, &rc);
            width_ = rc.right - rc.left;
            height_ = rc.bottom - rc.top;
        } else {
            DWORD style = WS_OVERLAPPEDWINDOW;
            RECT rc = {0, 0, w, h};
            AdjustWindowRectEx(&rc, style, FALSE, 0);
            hwnd_ = CreateWindowExA(0, cls, title.c_str(), style,
                                    CW_USEDEFAULT, CW_USEDEFAULT,
                                    rc.right - rc.left, rc.bottom - rc.top,
                                    nullptr, nullptr, hInst, nullptr);
            if (!hwnd_) return false;
            windowOwned_ = true;
            ShowWindow(hwnd_, SW_SHOW);
            UpdateWindow(hwnd_);
        }
        width_ = w;
        height_ = h;

        // ---- 创建 WGL OpenGL 上下文 ----
        hdc_ = GetDC(hwnd_);
        if (!hdc_) return true;   // 窗口可用，后续走软件回退

        PIXELFORMATDESCRIPTOR pfd = {};
        pfd.nSize = sizeof(pfd);
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = 32;
        pfd.cDepthBits = 24;
        pfd.cStencilBits = 8;
        pfd.iLayerType = PFD_MAIN_PLANE;

        int pf = ChoosePixelFormat(hdc_, &pfd);
        if (pf == 0 || !SetPixelFormat(hdc_, pf, &pfd)) return true;

        HGLRC legacy = wglCreateContext(hdc_);
        if (!legacy) return true;   // 驱动不支持 GL：窗口仍在，走软件回退
        if (!wglMakeCurrent(hdc_, legacy)) {
            wglDeleteContext(legacy);
            return true;
        }
        hglrc_ = legacy;

        // 尝试升级到 OpenGL 3.3 Core（失败保留兼容上下文即可，glad 在 3.3/兼容下都能跑）
        PFNWGLCREATECONTEXTATTRIBSARBPROC createAttribs = getCreateContextAttribs();
        if (createAttribs) {
            const int attribs[] = {
                WGL_CONTEXT_MAJOR_VERSION_ARB, 3,
                WGL_CONTEXT_MINOR_VERSION_ARB, 3,
                WGL_CONTEXT_PROFILE_MASK_ARB,  WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
                0
            };
            HGLRC core = createAttribs(hdc_, nullptr, attribs);
            if (core) {
                wglMakeCurrent(nullptr, nullptr);
                wglDeleteContext(hglrc_);
                hglrc_ = core;
                wglMakeCurrent(hdc_, hglrc_);
            }
        }
        // 开启 vsync（WGL_EXT_swap_control）
        if (PFNWGLSWAPINTERVALEXTPROC swapInt = getSwapInterval())
            swapInt(1);

        return true;
    }

    void destroyWindow() override {
        if (hglrc_) {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(hglrc_);
            hglrc_ = nullptr;
        }
        if (hdc_ && hwnd_) { ReleaseDC(hwnd_, hdc_); hdc_ = nullptr; }
        if (hwnd_ && windowOwned_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
    }

    void pump(InputState& state) override {
        MSG msg;
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
            if (msg.message == WM_QUIT) closeRequested_ = true;
        }

        // 同步窗口被拖动缩放后的客户区尺寸
        if (hwnd_) {
            int cw = (int)(intptr_t)GetPropA(hwnd_, "PyRecT3D_ClientW");
            int ch = (int)(intptr_t)GetPropA(hwnd_, "PyRecT3D_ClientH");
            if (cw > 0 && ch > 0) { width_ = cw; height_ = ch; }
        }

        // 键盘/鼠标状态（经典 GetAsyncKeyState）
        std::memset(state.keys, 0, sizeof(state.keys));
        for (int i = 1; i < static_cast<int>(Key::Count); ++i) {
            Key k = static_cast<Key>(i);
            if (k == Key::AltF4) continue; // AltF4 作为关闭信号，不作为普通按键
            if (k == Key::W) state.keys[i] = (GetAsyncKeyState('W') & 0x8000) != 0;
            else if (k == Key::A) state.keys[i] = (GetAsyncKeyState('A') & 0x8000) != 0;
            else if (k == Key::S) state.keys[i] = (GetAsyncKeyState('S') & 0x8000) != 0;
            else if (k == Key::D) state.keys[i] = (GetAsyncKeyState('D') & 0x8000) != 0;
            else if (k == Key::Space) state.keys[i] = (GetAsyncKeyState(VK_SPACE) & 0x8000) != 0;
            else if (k == Key::Escape) state.keys[i] = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
            else if (k == Key::MouseLeft) state.keys[i] = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
            else if (k == Key::MouseRight) state.keys[i] = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
            else if (k == Key::MouseMiddle) state.keys[i] = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0;
        }

        POINT p; GetCursorPos(&p);
        if (hwnd_) ScreenToClient(hwnd_, &p);
        state.mouseDeltaX = p.x - prevX_;
        state.mouseDeltaY = p.y - prevY_;
        state.mouseX = p.x; state.mouseY = p.y;
        prevX_ = p.x; prevY_ = p.y;
        state.mouseLocked = mouseLocked_;

        if (mouseLocked_ && hwnd_) {
            // ClipCursor 锁定
            RECT rc; GetClientRect(hwnd_, &rc);
            MapWindowPoints(hwnd_, nullptr, (LPPOINT)&rc, 2);
            ClipCursor(&rc);
            ShowCursor(FALSE);
        } else {
            ClipCursor(nullptr);
        }
    }

    bool keyDown(Key k, const InputState& s) const override {
        if (k == Key::AltF4) return false; // 关闭信号
        int idx = (int)k;
        if (idx < 0 || idx >= (int)Key::Count) return false;
        return s.keys[idx];
    }

    void lockMouse(bool locked) override { mouseLocked_ = locked; }
    void* nativeHandle() const override { return hwnd_; }

    void swapBuffers() override {
        if (hdc_ && hwnd_) {
            // DWM 合成开启时用 DwmFlush 对齐桌面合成节拍；否则仅 SwapBuffers
            DwmApi& dwm = DwmApi::get();
            if (dwm.flush && dwm.compositionEnabled()) dwm.flush();
            SwapBuffers(hdc_);
        }
    }

    bool makeCurrent() override {
        if (!hdc_ || !hglrc_) return false;
        return wglMakeCurrent(hdc_, hglrc_) != FALSE;
    }

    bool closeRequested() const override { return closeRequested_; }

    void setTitle(const std::string& title) override {
        if (hwnd_) SetWindowTextA(hwnd_, title.c_str());
    }

    void clientSize(int& w, int& h) const override { w = width_; h = height_; }

private:
    HWND hwnd_ = nullptr;
    HDC  hdc_ = nullptr;
    HGLRC hglrc_ = nullptr;
    bool windowOwned_ = true;
    int width_ = 0, height_ = 0;
    int prevX_ = 0, prevY_ = 0;
    bool mouseLocked_ = false;
    bool closeRequested_ = false;
};

PlatformImpl* createPlatform() { return new Win7Platform(); }

} // namespace pyrect3d
#endif // _WIN32
