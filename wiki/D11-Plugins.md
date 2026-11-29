# D11 插件层与命名前缀

## 背景

旧 D2L 为空实现；旧内部头若被外部插件直接包含，会直达内核深处，破坏封装且无法热重载。v0.3 新增 **D11 外部插件隔离层**：插件只经导出表与内核交互，内部结构不外露。

## 导出表 ABI 契约

- 导出表带**版本魔数**（`D11_MAGIC`）；加载首步校验魔数与版本，不符拒绝加载。
- 字段顺序 / 函数名 / 签名一旦锁定版本不可乱改；大改必须升级版本号。
- 插件导出**固定锚点** `D11_GetExportTable`，符号名永不更改。

## 加载链路（主程序侧）

```
加载 DLL/SO
  → 取锚点 D11_GetExportTable
  → 校验魔数 / 版本
  → 遍历导出项取函数指针
  → 映射为对外可调接口
```

```cpp
D11Plugin plugin;
if (plugin.load("plugins/foo.dll")) {
    using FooFn = void (*)(int);
    FooFn fn = nullptr;
    if (plugin.resolveTyped("foo_entry", fn)) fn(42);
}
```

## 命名前缀约定

| 前缀 | 调用路径 |
|------|----------|
| `OpenReact3D_*` | **Open React 3D 直调层**：直接调用引擎内核 / 内部资源，不经 DLL 二次封装 |
| `React3D_*` | **DLL / D11 外部导出层**：经导出表转发到内核，外部插件只允许碰这一层 |

## 兼容转换头

`#include <PyRecT3D/open_compat.h>`：旧的 `React3D_*` 直调写法会被宏直接映射到 `OpenReact3D_*` 直调层符号。该头只做符号名宏映射，不重新声明内部结构体，不穿透内核。

> 注意：DLL 外部导出层符号保持 `React3D_*` 不变；插件侧不要包含兼容头去直调 Open 内部符号。

---
返回 [[Home]]
