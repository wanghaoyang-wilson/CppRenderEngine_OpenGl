# PyRecT3D

**轻量 C++ 2D/3D 渲染引擎**，底层 OpenGL 3.3 Core ／ Android + Web 走 OpenGL ES 3.0（WebGL2）。既是可独立链接的 C++ 库（DLL / LIB），也通过 pybind11 提供 Python 扩展。

> 开发代号：PyRecT3D（Python + ReCursion + 3D）　版本 **0.3.0（开发中）**　许可证 **GPL-3.0**

## 产品由两部分组成

| 部分 | 头文件 | 适用场景 |
|------|--------|----------|
| 显式 API（Explicit） | `<PyRecT3D/explicit.h>` | 多窗口实例，或需要详细配置（自选后端、裁剪模块、手动挂载队列/UI/播放器） |
| 隐式 API（Implicit） | `<PyRecT3D/implicit.h>` | 最快入门：单窗口自动弱绑定，一行启动 |

## 功能总览

| 模块 | 能力 |
|------|------|
| 双消息队列 | 主队列（全局单例）+ 子队列（每窗口一个）；六级优先级：窗口输入 > 物理 > 碰撞 > 音效 > 媒体 > 普通 |
| 事件三层自动升级 | 状态机 → 内存槽(255) → 事件池(2^64-1)；自定义 tick 事件；禁用/删除区分；下标优先级；8 位分片懒加载（`event_pool.h`） |
| Modern UI | CheckBox / TabList / TreeList / ComboList；CSS 子集加载器；方形拖动安全区；可配置事件掩码（`modern_ui.h`） |
| 字体光栅化 | 内置默认字体兜底；加载 TTF / TTC；引用计数 + 字形缓存（`font.h`） |
| 私有视频包 | `.pr3dvid` 直解压、帧目录免解压；静态/动态缓存分层；帧哈希去重（`video_pack.h`） |
| D11 插件层 | 外部插件隔离层；导出表魔数校验；OpenReact3D 直调 / React3D 导出层命名隔离；兼容转换头（`d11.h` / `open_compat.h`） |
| 渲染 | 2D+3D 统一、Cube/ScreenCube、指令合并、脏区域局部更新、合成层特效、软光追、帧导出 |
| 双碰撞箱 | 物理碰撞箱（射线）+ 模型碰撞箱（内部精细碰撞） |
| 克隆 / 召唤 | clone（复制场上状态）+ summon（按模板新建） |
| 模型 IO | OBJ + MTL；轻量 ASCII FBX 静态网格、UV、法线与基础动画骨架 |
| 跳平台 | Windows（Win7+）/ Linux（X11）/ Android（NDK + GLES3）/ Web（WASM + WebGL2） |

## 明确边界

- 不内置游戏逻辑，只提供渲染 / 输入 / 消息 / 碰撞 / 媒体能力
- 仅软件光追，不含硬件光追（Vulkan 后端留作未来可选）
- 不支持 Apple 平台（不引入 Xcode / Objective-C 工具链）
- 图形化积木编辑器为独立项目，不属于本引擎主线

## 构建

### Python 构建管线（v0.3 新入口）

```bash
python build.py                                  # 交互菜单
python build.py --platform web  --target wasm --pack multi
python build.py --platform windows --target dll --pack single
```

| 路径 | 职责 |
|------|------|
| `build.py` | 根入口：菜单 / 命令行参数 |
| `build/dispatcher.py` | 调度器：关联仓库根目录、发现平台脚本、按名分发 |
| `build/windows.py` | 开始菜单定位 VS/VC/cl.exe + 路径缓存 |
| `build/linux.py` | PATH 探测 g++/gcc + 缓存 |
| `build/android.py` | NDK / Android Studio 提示，可选交叉编译项目 |
| `build/web.py` | EMSDK 检测，可选自动下载，emcc 编译 WASM |
| `build/lib/` | 公共库：utf8（中文编码）、cache、path_probe、manifest、pack |

产物支持单包（single）与多包（multi）两种模式。旧脚本 `build.bat` / `build.sh` 保留兼容；`CMakeLists.txt` 仅作 IDE / 包管理可选路径。

### 调用侧接入

- DLL：include 只加 `cpp/include`，`LoadLibraryA` + `GetProcAddress`。
- LIB：工程加 `/DPYRECT3D_STATIC=1`，再链接导入库 / 静态库。

## 跳平台分发

| 平台 | 目录 | 说明 |
|------|------|------|
| Windows / Linux | 源码 + 构建脚本 | 用户本地编译（DLL 或 LIB） |
| Web (WASM) | `WEB/` | 预编译交付：single-package 单包、multi-package 主包 + 资源分片 + manifest 断点续传 |
| Android | `Android/apk/` | NDK + Gradle，GLES3 后端与 Web 共用；当前为占位契约 |

## 目录结构

```
PyRecT3D/
├── build.py / build/        # Python 构建管线
├── build.bat / build.sh    # 旧构建脚本（兼容）
├── CMakeLists.txt          # 可选 IDE / 包管理路径
├── cpp/
│   ├── LAYOUT.md           # 目录分类规范
│   ├── include/PyRecT3D/   # 对外契约头文件（仅声明）
│   └── src/                # foundation / core / graphics / ui / physics / media / audio / bindings
├── examples_cpp/           # 示例工程
├── tests/                  # 无头冒烟测试
├── docs/                   # API.md + API.docx
├── WEB/                    # WASM 单包 / 多包 + 桥接层
├── Android/apk/            # APK 占位
└── wiki/                   # GitHub Wiki 页源文件
```

## 平台与图形约束

| 项 | 要求 |
|----|------|
| Windows | 最低 Win7（经典 Win32 消息机制，不用 Win10+ 专属 API） |
| Linux | X11（不默认 Wayland） |
| 桌面图形 | OpenGL 3.3 Core |
| Android / Web | OpenGL ES 3.0（WebGL2） |
| Apple | 不支持 |

## License

GNU General Public License v3.0（GPL-3.0）— 见 [`LICENSE`](LICENSE)。
