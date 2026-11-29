# Modern UI（组件库 / CSS 子集 / 拖动安全区）

v0.3 的 UI 主线：取代旧 MFC 风格干瘪组件池，面向玩家 DIY。底层仍依托引擎原有画布原语（画点 / 画线 / 画面），美化走 CSS 子集加载器。

## 新增组件

| 组件 | 类 | 说明 |
|------|----|------|
| 布尔选择框 | `CheckBox` | 勾选状态 + `onToggle` 回调 |
| 标签页 | `TabList` | 多面板切换 + `onTabChanged` |
| 树形列表 | `TreeList` | 节点折叠 / 展开 / 选中 |
| 下拉选择框 | `ComboList` | 选项浮层 + `onSelect` |

## CSS 子集加载器

`StyleSheet::parse(css)` 只解析子集属性，不支持完整 CSS 与选择器嵌套：

- 颜色：`background` / `border` / `color`
- `border-radius`（圆角）、`border-width`（边框宽度）
- `opacity`（透明度）
- `padding` / `padding-l/r/t/b`（内边距）
- `font-family`（对接字体系统别名）

样式按状态分：`normal` / `hover` / `pressed` / `disabled`。

## 拖动安全区

- 组件标记 `draggable`（`DragController::setDraggable`）。
- 安全区固定**方形**（`Rect`），通过 `setSafeArea` 指定。
- 安全区内优先触发拖动；默认屏蔽其它事件。
- `setAllowedEvents(mask)` 可放开组合事件（Hover / Click / Drag / Enter / Exit / Press / Release）。
- 拖动时 `updateDrag` 输出相对上一帧的位移 `dx/dy`。

## 事件托管

每个新组件内部持有 `EventHub`，组件交互事件进入三层自动升级体系（见 [[Event Pool]]）。

## 示例

```cpp
#include <PyRecT3D/modern_ui.h>
using namespace pyrect3d;

ComboList* combo = new ComboList(Rect{20, 20, 200, 32});
combo->addItem("选项 A", "a");
combo->addItem("选项 B", "b");
combo->onSelect = [](int idx, const ComboItem& item) { /* ... */ };
```

---
返回 [[Home]] · 事件底层见 [[Event Pool]]
