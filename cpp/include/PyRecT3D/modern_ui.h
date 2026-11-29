// ============================================================
//  PyRecT3D/modern_ui.h — Modern UI 组件库（契约层，仅声明）
//
//  定位：取代旧 MFC 风格干瘪组件池，面向玩家 DIY。
//  底层依托引擎原有画布原语（画点 / 画线 / 画面），美化走 CSS 子集加载器。
// ============================================================
#pragma once
#include "export.h"
#include "gui.h"
#include "message.h"
#include "event_pool.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace pyrect3d {

struct PYRECT3D_API Color {
    float r = 0.f, g = 0.f, b = 0.f, a = 1.f;
    Color() = default;
    Color(float r_, float g_, float b_, float a_ = 1.f) : r(r_), g(g_), b(b_), a(a_) {}
};

struct PYRECT3D_API StyleState {
    Color background{0.12f, 0.12f, 0.14f, 1.f};
    Color border{0.30f, 0.30f, 0.32f, 1.f};
    Color text{0.92f, 0.92f, 0.92f, 1.f};
    float radius = 4.f;
    float borderWidth = 1.f;
    float opacity = 1.f;
    float padL = 6.f, padR = 6.f, padT = 4.f, padB = 4.f;
};

struct PYRECT3D_API Style {
    StyleState normal;
    StyleState hover;
    StyleState pressed;
    StyleState disabled;
    std::string fontAlias;
};

class PYRECT3D_API StyleSheet {
public:
    StyleSheet();
    ~StyleSheet();
    bool parse(const std::string& css);
    const Style& style(const std::string& selector) const;
    void setStyle(const std::string& selector, const Style& s);
private:
    struct Impl;
    Impl* impl_;
};

enum class PYRECT3D_API GuiEventFlag : std::uint32_t {
    None    = 0,
    Hover   = 1u << 0,
    Click   = 1u << 1,
    Drag    = 1u << 2,
    Enter   = 1u << 3,
    Exit    = 1u << 4,
    Press   = 1u << 5,
    Release = 1u << 6,
    All     = 0xFFFFFFFFu,
};

class PYRECT3D_API DragController {
public:
    DragController();
    void setDraggable(bool draggable);
    bool draggable() const;
    void setSafeArea(const Rect& area);
    const Rect& safeArea() const;
    void setAllowedEvents(std::uint32_t mask);
    std::uint32_t allowedEvents() const;
    bool inSafeArea(float x, float y) const;
    void beginDrag(float x, float y);
    void updateDrag(float x, float y, float& dx, float& dy);
    bool dragging() const;
private:
    bool draggable_ = false;
    Rect safeArea_;
    std::uint32_t allowed_ = static_cast<std::uint32_t>(GuiEventFlag::Hover)
                           | static_cast<std::uint32_t>(GuiEventFlag::Click)
                           | static_cast<std::uint32_t>(GuiEventFlag::Drag);
    bool dragging_ = false;
    float lastX_ = 0.f, lastY_ = 0.f;
};

class PYRECT3D_API CheckBox : public Widget {
public:
    CheckBox(const Rect& r, const std::string& text = "");
    void onEvent(const GuiEvent& e) override;
    void draw() override;
    bool checked = false;
    std::string text;
    Style style;
    DragController drag;
    std::function<void(bool)> onToggle;
private:
    EventHub hub_;
};

struct PYRECT3D_API Tab {
    std::string label;
    std::string id;
};

class PYRECT3D_API TabList : public Widget {
public:
    explicit TabList(const Rect& r);
    void onEvent(const GuiEvent& e) override;
    void draw() override;
    void addTab(const std::string& id, const std::string& label);
    std::size_t tabCount() const;
    int  currentIndex() const;
    void setCurrentIndex(int idx);
    Style style;
    std::function<void(int index, const std::string& tabId)> onTabChanged;
private:
    struct Impl;
    Impl* impl_;
    EventHub hub_;
};

struct PYRECT3D_API TreeNode {
    std::string id;
    std::string label;
    bool expanded = false;
    bool selected = false;
    std::vector<TreeNode> children;
};

class PYRECT3D_API TreeList : public Widget {
public:
    explicit TreeList(const Rect& r);
    void onEvent(const GuiEvent& e) override;
    void draw() override;
    TreeNode& root();
    void setRoot(const TreeNode& root);
    void clearSelection();
    Style style;
    std::function<void(const std::string& nodeId)> onSelect;
    std::function<void(const std::string& nodeId, bool expanded)> onToggleExpand;
private:
    struct Impl;
    Impl* impl_;
    EventHub hub_;
};

struct PYRECT3D_API ComboItem {
    std::string label;
    std::string value;
};

class PYRECT3D_API ComboList : public Widget {
public:
    explicit ComboList(const Rect& r);
    void onEvent(const GuiEvent& e) override;
    void draw() override;
    void addItem(const std::string& label, const std::string& value);
    std::size_t itemCount() const;
    int  selectedIndex() const;
    void setSelectedIndex(int idx);
    const ComboItem& selectedItem() const;
    Style style;
    std::function<void(int index, const ComboItem& item)> onSelect;
private:
    struct Impl;
    Impl* impl_;
    EventHub hub_;
};

} // namespace pyrect3d
