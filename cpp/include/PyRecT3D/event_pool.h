// ============================================================
//  PyRecT3D/event_pool.h — 事件三层自动升级体系（契约层，仅声明）
//
//  升级链（内核自动判定，业务/显示 API 均无法强制控制）：
//
//    StateMachine（默认，单状态，轻量）
//        │ 出现拖动 / 多事件并存
//        ▼
//    EventSlot（内存槽，由内存池改造，高速区 0..255，上限 255）
//        │ 槽满
//        ▼
//    EventPool（事件池 / 状态池，理论上限 2^64-1，8 位分片懒加载）
//
//  规则：
//  - 事件池下标越靠前优先级越高；调度按下标升序派发。
//  - 自定义事件：每 tick 检查谓词，返回 true 则把事件码纳入本轮派发。
//  - 禁用事件：通配订阅（事件码 0 = 接收全部）收不到；只有单独订阅该事件
//    绑定的函数仍可被消息循环收到。
//  - 删除事件：从索引表踢掉；索引占位仍在，但 tick 函数已无；不可恢复，
//    想加回来只能手动重新注册实现。
//  - 内存池由多个 8 位列表组成：index 高位定位分片，低 8 位定位片内。
// ============================================================
#pragma once
#include "export.h"
#include <cstdint>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace pyrect3d {

// ---------- 三层级别 ----------
enum class PYRECT3D_API EventTier : std::int32_t {
    StateMachine = 0,   // 默认：单状态容器
    EventSlot    = 1,   // 内存槽：高速区，上限 255
    EventPool    = 2,   // 事件池：8 位分片，理论上限 2^64-1
};

// ---------- 常量 ----------
// 内存槽高速区容量（0..255）
constexpr std::size_t EVENT_SLOT_CAPACITY = 255;
// 事件池理论最大容量：2^64 - 1
constexpr std::uint64_t EVENT_POOL_MAX = UINT64_MAX;
// 每个 8 位分片大小
constexpr std::size_t EVENT_POOL_CHUNK = 256;

// ---------- 事件记录 ----------
struct PYRECT3D_API EventRecord {
    std::uint64_t id = 0;          // 事件唯一 id
    std::int32_t  code = 0;       // 事件码（0 = 通配/全部）
    std::int32_t  priority = 0;    // 下标优先级：越小越先派发
    bool disabled = false;         // 禁用：通配订阅收不到，单独订阅仍可收到
    bool removed  = false;         // 删除：索引占位在，tick 函数已无
    std::function<void(const struct Message&)> handler;
    // 自定义事件谓词：每 tick 调用，返回 true 本轮派发
    std::function<bool()> predicate;
};

// ---------- 事件托管器（封装三级自动升级） ----------
class PYRECT3D_API EventHub {
public:
    EventHub();
    ~EventHub();

    EventHub(const EventHub&) = delete;
    EventHub& operator=(const EventHub&) = delete;

    // 注册固定事件，返回事件 id。handler 为单独绑定的处理函数。
    std::uint64_t registerEvent(std::int32_t code, EventHandler handler);

    // 注册自定义事件：每 tick 执行 predicate，返回 true 则派发 handler。
    std::uint64_t registerCustomEvent(std::int32_t code,
                                      std::function<bool()> predicate,
                                      EventHandler handler);

    // 单独订阅某事件（绑定函数；禁用状态下仍可收到）。
    void subscribe(std::uint64_t id, EventHandler handler);

    // 通配订阅：接收全部未禁用事件（事件码 0 语义）。
    void subscribeWildcard(EventHandler handler);

    // 禁用 / 启用事件。禁用不删除函数；单独订阅不受影响。
    bool disableEvent(std::uint64_t id);
    bool enableEvent(std::uint64_t id);

    // 删除事件：移除 tick 函数，索引占位保留；不可恢复。
    bool removeEvent(std::uint64_t id);

    // 每 tick：检查自定义谓词，按优先级（下标升序）派发就绪事件。
    void tick();

    // 当前所处层级（自动升级，只读）。
    EventTier tier() const;
    std::size_t count() const;
    std::size_t capacity() const;

private:
    struct Impl;
    Impl* impl_;
};

} // namespace pyrect3d
