# Event Pool（事件三层自动升级）

v0.3 引入的事件托管体系，为 Modern UI 大量交互（拖动 + hover + 点击 + 展开收起等并存）提供底层支撑。

## 升级链（内核自动判定）

```
StateMachine（默认，单状态，轻量）
    │ 出现拖动 / 多事件并存
    ▼
EventSlot（内存槽，由内存池改造，高速区 0..255，上限 255）
    │ 槽满
    ▼
EventPool（事件池 / 状态池，理论上限 2^64-1，8 位分片懒加载）
```

- 升级完全由内核依据并发事件数量自动判定，**业务 API / 显示 API 都无法强制控制层级**。
- `EventHub` 封装三级存储，对外只暴露注册 / 订阅 / 派发接口。

## 容量与寻址

| 层级 | 容量 | 说明 |
|------|------|------|
| StateMachine | 1 | 单状态容器，最轻量 |
| EventSlot | 255 | 高速槽区，0..255 直接索引 |
| EventPool | 2^64 - 1 | 多个 8 位分片；index 高位定位分片，低 8 位定位片内；分片懒加载 |

## 优先级

事件池下标越靠前（注册顺序越早）优先级越高；派发按下标升序，先注册先派发。

## 自定义事件

每 tick 执行事件谓词，返回 `true` 才纳入本轮派发：

```cpp
EventHub hub;
hub.registerCustomEvent(/*code=*/1001, [] { return someCondition(); },
    [](const Message& m) { /* 处理 */ });
```

## 禁用 vs 删除

| 操作 | 行为 | 可否恢复 |
|------|------|----------|
| 禁用（disable） | 通配订阅（事件码 0 = 接收全部）收不到；**单独订阅绑定的函数仍可被消息循环收到** | 可重新启用 |
| 删除（remove） | 从索引表踢掉；索引占位仍在，但 tick 函数已清空 | **不可恢复**，只能手动重新注册实现 |

## 常用接口

```cpp
std::uint64_t id = hub.registerEvent(code, handler);
hub.subscribe(id, anotherHandler);
hub.subscribeWildcard(handler);   // 接收全部未禁用事件
hub.disableEvent(id);
hub.enableEvent(id);
hub.removeEvent(id);
hub.tick();                       // 检查谓词 + 按优先级派发
EventTier tier = hub.tier();
```

---
返回 [[Home]] · 消息队列基础见 [[Event Model]]
