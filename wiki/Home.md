# PyRecT3D Wiki

**轻量 C++ 2D/3D 渲染引擎** — OpenGL 3.3 Core ／ Android + Web 走 OpenGL ES 3.0（WebGL2）。
版本 0.3.0（开发中）· GPL-3.0 · 支持 Windows（Win7+）/ Linux（X11）/ Android / Web(WASM)

---

## 从这里开始

| 我想…… | 看这一页 |
|--------|----------|
| 5 分钟跑起来一个方块 | [[Quick Start]] |
| 搞清显式 API 和隐式 API 该用哪个 | [[Explicit vs Implicit]] |
| 查某个函数怎么调 | [[API Reference]] |
| 理解消息队列与优先级 | [[Event Model]] |
| 了解事件三层自动升级 | [[Event Pool]] |
| 用 Modern UI 组件 / CSS 子集 / 拖动安全区 | [[Modern UI]] |
| 加载自定义字体（TTF/TTC） | [[Fonts]] |
| 私有视频包 / 帧目录 / 缓存生命周期 | [[Video Pack]] |
| 接入 D11 外部插件 / 命名前缀 | [[D11 Plugins]] |
| 编译 DLL / LIB，裁剪模块 | [[Build]] |
| 发到网页 | [[WASM Packaging]] |
| 上安卓 | [[Android]] |
| 避免崩溃与显存泄漏 | [[Hard Constraints]] |

---

## 0.3 核心特性

- **Modern UI**：CheckBox / TabList / TreeList / ComboList，CSS 子集加载器，方形拖动安全区
- **事件三层自动升级**：状态机 → 内存槽(255) → 事件池(2^64-1)，自定义 tick 事件，禁用/删除区分
- **自定义字体**：TTF/TTC 加载，默认字体兜底，引用计数 + 字形缓存
- **私有视频包**：.pr3dvid 直解压、帧目录免解压、静态/动态缓存分层、帧哈希去重
- **D11 插件隔离层**：导出表魔数校验，OpenReact3D 直调 / React3D 导出层命名隔离
- **Python 构建管线**：build.py 入口 + build/ 调度器与四平台脚本 + build/lib 公共库
- **既有能力**：双消息队列、六级优先级、渲染指令合并 + 脏区域更新、双碰撞箱、克隆/召唤、视频即材质

---

## 目录导航（仓库）

| 路径 | 内容 |
|------|------|
| cpp/include/PyRecT3D/ | 对外契约头文件（只有声明） |
| cpp/src/ | 内核实现（core / graphics / ui / physics / media / audio / foundation / bindings） |
| build.py · build/ | Python 构建管线（调度器 + 平台脚本 + lib 公共库） |
| docs/API.md · docs/API.docx | 权威接口文档 |
| WEB/ | WASM 单包 / 多包 + JS 桥接层 |
| Android/apk/ | APK 占位契约 |
| examples_cpp/ | 示例工程 |
| tests/ | 无头冒烟测试 |

---

## 明确边界

- 不内置游戏逻辑，只提供引擎能力
- 仅软件光追，无硬件光追（Vulkan 后端留作未来可选）
- **不支持 Apple 平台**（不引入 Xcode / Objective-C 工具链）
- 图形化积木编辑器为独立项目，不属于本引擎主线

---

*PyRecT3D v0.3.0 · GPL-3.0*
