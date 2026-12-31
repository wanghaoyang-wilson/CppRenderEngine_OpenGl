// ============================================================
//  PyRecT3D — x11_input.cpp
//  Linux 平台实现（基于 X11，不默认 Wayland）
//
//  关键点：
//  - X11 窗口 + XOpenDisplay 消息循环
//  - 鼠标锁定：XGrabPointer + XWarpPointer
//  - Alt+F4 / 窗口关闭 → WM_DELETE_WINDOW
//  - GL 上下文：GLX（优先 OpenGL 3.3 Core，失败回落 GLX 默认上下文）
// ============================================================
#if defined(__linux__) && !defined(_WIN32) && !defined(__ANDROID__)
#include "platform_private.h"
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/Xutil.h>
#include <GL/glx.h>
#include <GL/glxext.h>
#include <cstring>
#include <cstdint>

namespace pyrect3d {

namespace {

typedef GLXContext (*PFNGLXCREATECONTEXTATTRIBSARBPROC)(Display*, GLXFBConfig,
                                                        GLXContext, Bool,
                                                        const int*);

int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

} // namespace

class X11Platform : public PlatformImpl {
public:
    X11Platform() = default;
    ~X11Platform() override { destroyWindow(); }

    bool createWindow(int w, int h, const std::string& title, void* nativeWnd) override {
        dpy_ = XOpenDisplay(nullptr);
        if (!dpy_) return false;
        screen_ = DefaultScreen(dpy_);

        Window root = RootWindow(dpy_, screen_);

        // ---- 选择支持 GLX 的 FBConfig ----
        const int fbAttribs[] = {
            GLX_X_RENDERABLE,  True,
            GLX_DRAWABLE_TYPE, GLX_WINDOW_BIT,
            GLX_RENDER_TYPE,   GLX_RGBA_BIT,
            GLX_X_VISUAL_TYPE, GLX_TRUE_COLOR,
            GLX_RED_SIZE,      8,
            GLX_GREEN_SIZE,    8,
            GLX_BLUE_SIZE,     8,
            GLX_ALPHA_SIZE,    8,
            GLX_DEPTH_SIZE,    24,
            GLX_DOUBLEBUFFER,  True,
            None
        };
        int fbCount = 0;
        GLXFBConfig* fbc = glXChooseFBConfig(dpy_, screen_, fbAttribs, &fbCount);
        GLXFBConfig fb = nullptr;
        XVisualInfo* vi = nullptr;
        if (fbc && fbCount > 0) {
            fb = fbc[0];
            vi = glXGetVisualFromFBConfig(dpy_, fb);
            XFree(fbc);
        }

        if (vi) {
            // 走 GLX 路径：按 FBConfig 的 visual 建窗口
            colormap_ = XCreateColormap(dpy_, root, vi->visual, AllocNone);
            XSetWindowAttributes attrs = {};
            attrs.colormap = colormap_;
            attrs.border_pixel = 0;
            attrs.event_mask = ExposureMask | KeyPressMask | KeyReleaseMask |
                               ButtonPressMask | ButtonReleaseMask |
                               PointerMotionMask | StructureNotifyMask;
            if (nativeWnd) {
                win_ = (Window)(uintptr_t)nativeWnd;
                windowOwned_ = false;
            } else {
                win_ = XCreateWindow(dpy_, root, 0, 0, (unsigned)w, (unsigned)h, 0,
                                     vi->depth, InputOutput, vi->visual,
                                     CWColormap | CWEventMask, &attrs);
                if (!win_) { XFree(vi); XCloseDisplay(dpy_); dpy_ = nullptr; return false; }
                windowOwned_ = true;
                XStoreName(dpy_, win_, title.c_str());
                XMapWindow(dpy_, win_);
            }
            XFree(vi);
        } else {
            // 退化路径：不支持 GLX 时仍创建普通窗口（输入/软件回退可用）
            XVisualInfo vinfo = {};
            if (!XMatchVisualInfo(dpy_, screen_, 24, TrueColor, &vinfo)) {
                XCloseDisplay(dpy_); dpy_ = nullptr; return false;
            }
            colormap_ = XCreateColormap(dpy_, root, vinfo.visual, AllocNone);
            XSetWindowAttributes attrs = {};
            attrs.colormap = colormap_;
            attrs.border_pixel = 0;
            attrs.event_mask = ExposureMask | KeyPressMask | KeyReleaseMask |
                               ButtonPressMask | ButtonReleaseMask |
                               PointerMotionMask | StructureNotifyMask;
            if (nativeWnd) {
                win_ = (Window)(uintptr_t)nativeWnd;
                windowOwned_ = false;
            } else {
                win_ = XCreateWindow(dpy_, root, 0, 0, (unsigned)w, (unsigned)h, 0,
                                     vinfo.depth, InputOutput, vinfo.visual,
                                     CWColormap | CWEventMask, &attrs);
                if (!win_) { XCloseDisplay(dpy_); dpy_ = nullptr; return false; }
                windowOwned_ = true;
                XStoreName(dpy_, win_, title.c_str());
                XMapWindow(dpy_, win_);
            }
        }

        // 窗口关闭协议 (Alt+F4 / WM_DELETE_WINDOW)
        wmDelete_ = XInternAtom(dpy_, "WM_DELETE_WINDOW", False);
        XSetWMProtocols(dpy_, win_, &wmDelete_, 1);

        // ---- 创建 GLX 上下文：优先 3.3 Core，失败回落默认上下文 ----
        if (fb) {
            PFNGLXCREATECONTEXTATTRIBSARBPROC createAttribs =
                (PFNGLXCREATECONTEXTATTRIBSARBPROC)glXGetProcAddressARB(
                    (const GLubyte*)"glXCreateContextAttribsARB");
            if (createAttribs) {
                int ctxAttribs[] = {
                    GLX_CONTEXT_MAJOR_VERSION_ARB, 3,
                    GLX_CONTEXT_MINOR_VERSION_ARB, 3,
                    GLX_CONTEXT_PROFILE_MASK_ARB,  GLX_CONTEXT_CORE_PROFILE_BIT_ARB,
                    None
                };
                ctx_ = createAttribs(dpy_, fb, nullptr, True, ctxAttribs);
            }
            if (!ctx_) ctx_ = glXCreateNewContext(dpy_, fb, GLX_RGBA_TYPE, nullptr, True);
            if (ctx_) {
                glXMakeCurrent(dpy_, win_, ctx_);
                glCtxOk_ = (glXGetCurrentContext() != nullptr);
            }
        }

        // 键盘映射
        keycodeW_ = XKeysymToKeycode(dpy_, XK_w);
        keycodeA_ = XKeysymToKeycode(dpy_, XK_a);
        keycodeS_ = XKeysymToKeycode(dpy_, XK_s);
        keycodeD_ = XKeysymToKeycode(dpy_, XK_d);
        keycodeSpace_ = XKeysymToKeycode(dpy_, XK_space);
        keycodeEsc_ = XKeysymToKeycode(dpy_, XK_Escape);

        width_ = w;
        height_ = h;
        return true;
    }

    void destroyWindow() override {
        if (dpy_) {
            if (ctx_) {
                glXMakeCurrent(dpy_, None, nullptr);
                glXDestroyContext(dpy_, ctx_);
                ctx_ = nullptr;
            }
            if (win_ && windowOwned_) XDestroyWindow(dpy_, win_);
            if (colormap_) { XFreeColormap(dpy_, colormap_); colormap_ = 0; }
            XCloseDisplay(dpy_);
            dpy_ = nullptr;
        }
        win_ = 0;
        glCtxOk_ = false;
    }

    void pump(InputState& state) override {
        if (!dpy_) return;
        while (XPending(dpy_)) {
            XEvent ev;
            XNextEvent(dpy_, &ev);
            switch (ev.type) {
                case KeyPress: {
                    KeyCode kc = ev.xkey.keycode;
                    if (kc == keycodeW_) state.keys[(int)Key::W] = true;
                    else if (kc == keycodeA_) state.keys[(int)Key::A] = true;
                    else if (kc == keycodeS_) state.keys[(int)Key::S] = true;
                    else if (kc == keycodeD_) state.keys[(int)Key::D] = true;
                    else if (kc == keycodeSpace_) state.keys[(int)Key::Space] = true;
                    else if (kc == keycodeEsc_) state.keys[(int)Key::Escape] = true;
                    // 收到按键后顺手刷新鼠标位置（避免只移动不点击时读不到）
                    state.mouseX = ev.xkey.x;
                    state.mouseY = ev.xkey.y;
                    break;
                }
                case KeyRelease: {
                    KeyCode kc = ev.xkey.keycode;
                    if (kc == keycodeW_) state.keys[(int)Key::W] = false;
                    else if (kc == keycodeA_) state.keys[(int)Key::A] = false;
                    else if (kc == keycodeS_) state.keys[(int)Key::S] = false;
                    else if (kc == keycodeD_) state.keys[(int)Key::D] = false;
                    else if (kc == keycodeSpace_) state.keys[(int)Key::Space] = false;
                    else if (kc == keycodeEsc_) state.keys[(int)Key::Escape] = false;
                    break;
                }
                case ButtonPress:
                    if (ev.xbutton.button == 1) state.keys[(int)Key::MouseLeft] = true;
                    else if (ev.xbutton.button == 3) state.keys[(int)Key::MouseRight] = true;
                    else if (ev.xbutton.button == 2) state.keys[(int)Key::MouseMiddle] = true;
                    state.mouseX = ev.xbutton.x;
                    state.mouseY = ev.xbutton.y;
                    break;
                case ButtonRelease:
                    if (ev.xbutton.button == 1) state.keys[(int)Key::MouseLeft] = false;
                    else if (ev.xbutton.button == 3) state.keys[(int)Key::MouseRight] = false;
                    else if (ev.xbutton.button == 2) state.keys[(int)Key::MouseMiddle] = false;
                    state.mouseX = ev.xbutton.x;
                    state.mouseY = ev.xbutton.y;
                    break;
                case MotionNotify:
                    state.mouseX = ev.xmotion.x;
                    state.mouseY = ev.xmotion.y;
                    break;
                case ConfigureNotify:
                    width_ = clip(ev.xconfigure.width, 1, 16384);
                    height_ = clip(ev.xconfigure.height, 1, 16384);
                    resized_ = true;
                    break;
                case DestroyNotify:
                    if (ev.xdestroywindow.window == win_) closeRequested_ = true;
                    break;
                case ClientMessage: {
                    if ((Atom)ev.xclient.data.l[0] == wmDelete_) closeRequested_ = true;
                    break;
                }
                default: break;
            }
        }
        state.mouseLocked = mouseLocked_;
        if (mouseLocked_ != grabbed_ && win_) {
            if (mouseLocked_) {
                // XGrabPointer 锁定鼠标
                XGrabPointer(dpy_, win_, True, 0, GrabModeAsync, GrabModeAsync,
                             win_, None, CurrentTime);
            } else {
                XUngrabPointer(dpy_, CurrentTime);
            }
            grabbed_ = mouseLocked_;
        }
    }

    bool keyDown(Key k, const InputState& s) const override {
        if (k == Key::AltF4) return false;
        int idx = (int)k;
        if (idx < 0 || idx >= (int)Key::Count) return false;
        return s.keys[idx];
    }

    void lockMouse(bool locked) override { mouseLocked_ = locked; }
    void* nativeHandle() const override { return (void*)(uintptr_t)win_; }

    void swapBuffers() override {
        if (dpy_ && win_ && ctx_) glXSwapBuffers(dpy_, win_);
    }

    bool makeCurrent() override {
        if (!dpy_ || !win_ || !ctx_) return false;
        return glXMakeCurrent(dpy_, win_, ctx_) != 0;
    }

    bool closeRequested() const override { return closeRequested_; }

    void setTitle(const std::string& title) override {
        if (dpy_ && win_) XStoreName(dpy_, win_, title.c_str());
    }

    void clientSize(int& w, int& h) const override { w = width_; h = height_; }

private:
    static int clip(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

    Display* dpy_ = nullptr;
    Window win_ = 0;
    Colormap colormap_ = 0;
    GLXContext ctx_ = nullptr;
    bool glCtxOk_ = false;
    bool windowOwned_ = true;
    int screen_ = 0;
    int width_ = 0, height_ = 0;
    bool resized_ = false;
    bool mouseLocked_ = false;
    bool grabbed_ = false;
    bool closeRequested_ = false;
    Atom wmDelete_ = 0;
    KeyCode keycodeW_ = 0, keycodeA_ = 0, keycodeS_ = 0, keycodeD_ = 0;
    KeyCode keycodeSpace_ = 0, keycodeEsc_ = 0;
};

PlatformImpl* createPlatform() { return new X11Platform(); }

} // namespace pyrect3d
#endif // __linux__
