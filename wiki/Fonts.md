# Fonts（文本光栅化 / 自定义字体）

v0.3 文本光栅化支持自定义字体：内置默认字体兜底，外部可加载 TTF / TTC 及其它后端可光栅化的文本字体格式。

## 加载与回退

```cpp
FontDesc desc;
desc.path = "assets/ui.ttf";
desc.alias = "ui-main";
desc.size = 16.f;
FontAsset* font = FontManager::instance().loadFont(desc);
if (!font) font = FontManager::instance().defaultFont();  // 静默回退兜底
```

- 加载失败返回 `nullptr`，调用方回退默认字体，不崩溃。
- TTC 字体集合用 `collectionIndex` 指定子字体序号。

## 引用计数与销毁

- 字体资源带引用计数：`addRef()` / `release()`。
- **父资源必须等全部子依赖计数归零才允许销毁**（与引擎资源层级销毁规则一致）。
- 默认字体不可卸载；`tickUnload()` 只回收计数归零且非默认字体的资源。

## 字形缓存

字形按 `(字体, 字号, 字符码)` 缓存，避免每帧重复光栅化。

## 与 CSS 子集对接

`Style.fontAlias` 填写字体别名，由字体管理器反查 `FontAsset`。

---
返回 [[Home]] · UI 样式见 [[Modern UI]]
