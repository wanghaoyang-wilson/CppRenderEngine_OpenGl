// ============================================================
//  PyRecT3D — gui.cpp
//  自研极简 GUI 实现
//  组件：按钮/文本/输入框/复杂容器/滚动容器
//  事件：OnHover / OnClick + v0.2 组件级事件（Enter/Exit/Press/Release/Drag/DragOut/ClickOutside）
//  绘制：通过 Renderer 的 2D 矩形 / 点阵文本接口画到当前帧
//  支持贴图路径记录（实际贴图采样由渲染层按 texture() 读取）
//  不含：表格/树/标签页/Dock/动画/主题
// ============================================================
#include <PyRecT3D/gui.h>
#include <PyRecT3D/renderer.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace pyrect3d {

namespace {

// 当前正在绘制的渲染器（Gui::drawAll 期间有效）
Renderer* g_activeRenderer = nullptr;

inline void drawBox(Renderer* r, float x, float y, float w, float h,
                    float cr, float cg, float cb, float ca) {
    if (r) r->drawRect(x, y, w, h, cr, cg, cb, ca);
}

inline void drawBorder(Renderer* r, const Rect& rc, float t,
                       float cr, float cg, float cb, float ca) {
    if (!r) return;
    r->drawRect(rc.x, rc.y, rc.w, t, cr, cg, cb, ca);
    r->drawRect(rc.x, rc.y + rc.h - t, rc.w, t, cr, cg, cb, ca);
    r->drawRect(rc.x, rc.y, t, rc.h, cr, cg, cb, ca);
    r->drawRect(rc.x + rc.w - t, rc.y, t, rc.h, cr, cg, cb, ca);
}

inline void drawCenteredText(Renderer* r, const Rect& rc, const std::string& s,
                             float px, float cr, float cg, float cb) {
    if (!r || s.empty()) return;
    float tw = (float)s.size() * 6.f * px;
    float th = 7.f * px;
    float tx = rc.x + (rc.w - tw) * 0.5f;
    float ty = rc.y + (rc.h - th) * 0.5f;
    if (tx < rc.x + 2.f) tx = rc.x + 2.f;
    r->drawText(tx, ty, s, px, cr, cg, cb);
}

} // namespace

bool Rect::contains(float px, float py) const {
    return px >= x && px <= x+w && py >= y && py <= y+h;
}

// ---------- Widget ----------
Widget::Widget(const Rect& r) : rect_(r) {}
Widget::~Widget() {}
void Widget::setRect(const Rect& r) { rect_ = r; }
Rect Widget::rect() const { return rect_; }
void Widget::setVisible(bool v) { visible_ = v; }
bool Widget::visible() const { return visible_; }
void Widget::setTexture(const std::string& texPath) { texture_ = texPath; }
const std::string& Widget::texture() const { return texture_; }

// ---------- Button ----------
Button::Button(const Rect& r, const std::string& text)
    : Widget(r), text(text) {}

void Button::onEvent(const GuiEvent& e) {
    bool hov = visible_ && rect_.contains((float)e.mouseX, (float)e.mouseY);

    // 进入 / 离开
    if (hov && !hovered_) { if (onEnter) onEnter(); if (onHover) onHover(); }
    if (!hov && hovered_) { if (onExit) onExit(); }
    hovered_ = hov;

    // 按下
    if (e.pressed && hov) {
        pressed_ = true;
        draggedOut_ = false;
        if (onPress) onPress();
    }

    // 按住拖动
    if (e.dragMove && pressed_) {
        if (hov) {
            if (onDragMove) onDragMove(e.dragDx, e.dragDy);
        } else if (!draggedOut_) {
            draggedOut_ = true;
            if (onDragOut) onDragOut();
        }
    }

    // 松开
    if (e.released) {
        if (pressed_) {
            if (hov) {
                if (onRelease) onRelease();
                if (onClick) onClick();
            } else if (draggedOut_) {
                if (onClickOutside) onClickOutside();
            }
        } else if (e.clicked && hov) {
            // 外部直接构造的完整点击事件（无按下历史）
            if (onClick) onClick();
        }
        pressed_ = false;
        draggedOut_ = false;
    }
}

void Button::draw() {
    Renderer* r = g_activeRenderer;
    if (!r) return;
    float bgR = 0.25f, bgG = 0.28f, bgB = 0.34f;
    if (pressed_)      { bgR = 0.16f; bgG = 0.19f; bgB = 0.25f; }
    else if (hovered_) { bgR = 0.34f; bgG = 0.40f; bgB = 0.52f; }
    drawBox(r, rect_.x, rect_.y, rect_.w, rect_.h, bgR, bgG, bgB, 0.95f);
    drawBorder(r, rect_, 1.5f, 0.75f, 0.80f, 0.90f, 0.9f);
    drawCenteredText(r, rect_, text, 2.0f, 1.f, 1.f, 1.f);
}

// ---------- Text ----------
Text::Text(const Rect& r, const std::string& text)
    : Widget(r), text(text) {}
void Text::draw() {
    Renderer* r = g_activeRenderer;
    if (!r) return;
    float px = size > 0.f ? std::max(1.f, size / 8.f) : 2.f;
    r->drawText(rect_.x, rect_.y, text, px, 1.f, 1.f, 1.f);
}

// ---------- InputBox ----------
InputBox::InputBox(const Rect& r, const std::string& text)
    : Widget(r), text(text) {}
void InputBox::onEvent(const GuiEvent& e) {
    bool hov = visible_ && rect_.contains((float)e.mouseX, (float)e.mouseY);
    if (hov && (e.pressed || e.clicked)) focused = true;
    else if ((e.pressed || e.clicked) && !hov) focused = false;
}
void InputBox::draw() {
    Renderer* r = g_activeRenderer;
    if (!r) return;
    drawBox(r, rect_.x, rect_.y, rect_.w, rect_.h, 0.12f, 0.13f, 0.16f, 0.95f);
    drawBorder(r, rect_, 1.5f,
               focused ? 0.35f : 0.55f,
               focused ? 0.65f : 0.58f,
               focused ? 1.00f : 0.66f, 0.95f);
    r->drawText(rect_.x + 4.f, rect_.y + (rect_.h - 14.f) * 0.5f, text, 2.f, 0.95f, 0.95f, 0.95f);
    if (focused) {
        // 光标
        float cx = rect_.x + 4.f + (float)text.size() * 12.f;
        r->drawRect(cx, rect_.y + 4.f, 2.f, rect_.h - 8.f, 0.9f, 0.9f, 1.f, 1.f);
    }
}

// ---------- Container ----------
struct Container::Impl {
    std::vector<Widget*> children;
};
Container::Container(const Rect& r) : Widget(r), impl_(new Impl()) {}
Container::~Container() { delete impl_; }
void Container::addChild(Widget* w) { if (w) impl_->children.push_back(w); }
const std::vector<Widget*>& Container::children() const { return impl_->children; }
void Container::draw() {
    for (auto* c : impl_->children)
        if (c && c->visible()) c->draw();
}

// ---------- ScrollContainer ----------
ScrollContainer::ScrollContainer(const Rect& r) : Container(r) {}
void ScrollContainer::onEvent(const GuiEvent& e) {
    if (!visible_ || !rect_.contains((float)e.mouseX, (float)e.mouseY)) return;
    if (e.wheel != 0) {
        float maxScroll = std::max(0.f, contentHeight_ - rect_.h);
        scroll_ -= (float)e.wheel * 24.f;
        if (scroll_ < 0.f) scroll_ = 0.f;
        if (scroll_ > maxScroll) scroll_ = maxScroll;
    }
}
void ScrollContainer::setScroll(float offset) {
    if (offset < 0.f) offset = 0.f;
    scroll_ = offset;
}
float ScrollContainer::scroll() const { return scroll_; }
void ScrollContainer::draw() {
    contentHeight_ = 0.f;
    for (auto* c : children()) {
        if (!c) continue;
        Rect rc = c->rect();
        if (rc.y + rc.h > contentHeight_) contentHeight_ = rc.y + rc.h;
    }
    // 背景 + 裁剪窗口（仅绘制落在可视区域内的子组件；不改变子组件真实坐标）
    Renderer* r = g_activeRenderer;
    if (r) drawBox(r, rect_.x, rect_.y, rect_.w, rect_.h, 0.08f, 0.09f, 0.12f, 0.85f);
    for (auto* c : children()) {
        if (!c || !c->visible()) continue;
        Rect rc = c->rect();
        float sy = rc.y - scroll_;
        if (sy + rc.h < rect_.y || sy > rect_.y + rect_.h) continue; // 可视区外不画
        c->setRect(Rect{ rc.x, sy, rc.w, rc.h });
        c->draw();
        c->setRect(rc);
    }
    if (r) drawBorder(r, rect_, 1.f, 0.4f, 0.45f, 0.55f, 0.8f);
}

// ---------- Gui ----------
struct Gui::Impl {
    std::vector<Widget*> widgets;
    Renderer* renderer = nullptr;
};
Gui::Gui() : impl_(new Impl()) {}
Gui::~Gui() { delete impl_; }
void Gui::addWidget(Widget* w) { if (w) impl_->widgets.push_back(w); }
void Gui::removeWidget(Widget* w) {
    impl_->widgets.erase(std::remove(impl_->widgets.begin(), impl_->widgets.end(), w),
                         impl_->widgets.end());
}
void Gui::setRenderer(Renderer* renderer) { impl_->renderer = renderer; }

void Gui::dispatch(const GuiEvent& base) {
    // 逆序派发（上层组件优先）
    for (auto it = impl_->widgets.rbegin(); it != impl_->widgets.rend(); ++it) {
        if ((*it)->visible()) (*it)->onEvent(base);
    }
}
void Gui::drawAll() {
    Renderer* prev = g_activeRenderer;
    g_activeRenderer = impl_->renderer;
    for (auto* w : impl_->widgets) if (w && w->visible()) w->draw();
    g_activeRenderer = prev;
}

} // namespace pyrect3d
