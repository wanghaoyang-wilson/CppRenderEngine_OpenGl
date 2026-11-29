// ============================================================
//  PyRecT3D — src/ui/modern_ui.cpp
//  Modern UI 组件实现（占位骨架，渲染接入点见各 draw()）
// ============================================================
#include <PyRecT3D/modern_ui.h>
#include <unordered_map>

namespace pyrect3d {

struct StyleSheet::Impl {
    std::unordered_map<std::string, Style> rules;
    Style fallback;
};

StyleSheet::StyleSheet() : impl_(new Impl()) {}
StyleSheet::~StyleSheet() { delete impl_; }

bool StyleSheet::parse(const std::string& /*css*/) {
    // CSS 子集接入点：按行解析选择器 { 属性: 值; }，填充 impl_->rules。
    return true;
}

const Style& StyleSheet::style(const std::string& selector) const {
    auto it = impl_->rules.find(selector);
    return it == impl_->rules.end() ? impl_->fallback : it->second;
}

void StyleSheet::setStyle(const std::string& selector, const Style& s) {
    impl_->rules[selector] = s;
}

DragController::DragController() = default;
void DragController::setDraggable(bool d) { draggable_ = d; }
bool DragController::draggable() const { return draggable_; }
void DragController::setSafeArea(const Rect& area) { safeArea_ = area; }
const Rect& DragController::safeArea() const { return safeArea_; }
void DragController::setAllowedEvents(std::uint32_t mask) { allowed_ = mask; }
std::uint32_t DragController::allowedEvents() const { return allowed_; }
bool DragController::inSafeArea(float x, float y) const { return safeArea_.contains(x, y); }
void DragController::beginDrag(float x, float y) { dragging_ = true; lastX_ = x; lastY_ = y; }
void DragController::updateDrag(float x, float y, float& dx, float& dy) {
    dx = x - lastX_; dy = y - lastY_; lastX_ = x; lastY_ = y;
}
bool DragController::dragging() const { return dragging_; }

CheckBox::CheckBox(const Rect& r, const std::string& text) : Widget(r), text(text) {}
void CheckBox::onEvent(const GuiEvent& e) {
    bool inside = visible_ && rect_.contains((float)e.mouseX, (float)e.mouseY);
    if (inside && e.clicked) { checked = !checked; if (onToggle) onToggle(checked); }
}
void CheckBox::draw() { /* 接入点：按 style 绘制方框 + 勾选 + 文本 */ }

struct TabList::Impl {
    std::vector<Tab> tabs;
    int current = -1;
};
TabList::TabList(const Rect& r) : Widget(r), impl_(new Impl()) {}
void TabList::addTab(const std::string& id, const std::string& label) {
    impl_->tabs.push_back(Tab{label, id});
    if (impl_->current < 0) impl_->current = 0;
}
std::size_t TabList::tabCount() const { return impl_->tabs.size(); }
int TabList::currentIndex() const { return impl_->current; }
void TabList::setCurrentIndex(int idx) {
    if (idx < 0 || idx >= (int)impl_->tabs.size()) return;
    if (impl_->current == idx) return;
    impl_->current = idx;
    if (onTabChanged) onTabChanged(idx, impl_->tabs[idx].id);
}
void TabList::onEvent(const GuiEvent& e) { (void)e; }
void TabList::draw() { /* 接入点：标签条 + 当前面板占位 */ }

struct TreeList::Impl {
    TreeNode root;
    std::string selectedId;
};
TreeList::TreeList(const Rect& r) : Widget(r), impl_(new Impl()) {}
TreeNode& TreeList::root() { return impl_->root; }
void TreeList::setRoot(const TreeNode& root) { impl_->root = root; }
void TreeList::clearSelection() { impl_->selectedId.clear(); }
void TreeList::onEvent(const GuiEvent& e) { (void)e; }
void TreeList::draw() { /* 接入点：递归绘制可见节点与缩进线 */ }

struct ComboList::Impl {
    std::vector<ComboItem> items;
    int selected = -1;
    bool open = false;
};
ComboList::ComboList(const Rect& r) : Widget(r), impl_(new Impl()) {}
void ComboList::addItem(const std::string& label, const std::string& value) {
    impl_->items.push_back(ComboItem{label, value});
}
std::size_t ComboList::itemCount() const { return impl_->items.size(); }
int ComboList::selectedIndex() const { return impl_->selected; }
void ComboList::setSelectedIndex(int idx) {
    if (idx < 0 || idx >= (int)impl_->items.size()) return;
    impl_->selected = idx;
    if (onSelect) onSelect(idx, impl_->items[idx]);
}
const ComboItem& ComboList::selectedItem() const {
    static ComboItem empty;
    return impl_->selected >= 0 ? impl_->items[impl_->selected] : empty;
}
void ComboList::onEvent(const GuiEvent& e) { (void)e; }
void ComboList::draw() { /* 接入点：当前选中项 + 展开浮层 */ }

} // namespace pyrect3d
