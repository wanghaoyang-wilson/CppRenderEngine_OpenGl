// ============================================================
//  PyRecT3D — src/core/event_pool.cpp
//  事件三层自动升级实现（状态机 → 内存槽 → 事件池）
//
//  说明：本文件只做事件托管、升级判定与优先级派发；不触碰 GL/平台。
//  升级完全由内核依据并发事件数量自动判定，业务 API 无法强制锁定层级。
// ============================================================
#include <PyRecT3D/event_pool.h>
#include <PyRecT3D/message.h>
#include <algorithm>
#include <mutex>
#include <unordered_map>

namespace pyrect3d {
namespace {
std::atomic<std::uint64_t> g_eventSerial{1};
}

struct EventHub::Impl {
    mutable std::mutex mtx;
    EventTier tier = EventTier::StateMachine;

    // 三级存储：recordId → 记录。统一用一张表承载，层级只决定容量与寻址策略。
    std::unordered_map<std::uint64_t, EventRecord> records;
    std::vector<EventHandler> wildcardHandlers;

    // 事件池分片：chunk 序号 → 该片内 256 槽（懒加载）。
    // 0..255 为高速槽区；超出后进入分片事件池。
    std::unordered_map<std::size_t, std::vector<std::uint64_t>> poolChunks;

    std::uint64_t nextId() { return g_eventSerial.fetch_add(1); }

    // 自动升级判定：并发可托管事件数超过当前层级容量即上一级。
    void reconcileTierLocked() {
        const std::size_t n = records.size();
        if (tier == EventTier::StateMachine) {
            // 状态机只能容纳一种活动状态；出现第二个并存事件即升内存槽。
            if (n > 1) tier = EventTier::EventSlot;
        }
        if (tier == EventTier::EventSlot) {
            if (n > EVENT_SLOT_CAPACITY) tier = EventTier::EventPool;
        }
    }

    // 确保事件池分片存在并定位片内槽位。
    void ensureChunkLocked(std::uint64_t index) {
        if (tier != EventTier::EventPool) return;
        std::size_t chunk = static_cast<std::size_t>(index >> 8);
        auto it = poolChunks.find(chunk);
        if (it == poolChunks.end()) {
            poolChunks.emplace(chunk, std::vector<std::uint64_t>(EVENT_POOL_CHUNK, 0));
        }
    }
};

EventHub::EventHub() : impl_(new Impl()) {}
EventHub::~EventHub() { delete impl_; }

std::uint64_t EventHub::registerEvent(std::int32_t code, EventHandler handler) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    std::uint64_t id = impl_->nextId();
    EventRecord rec;
    rec.id = id;
    rec.code = code;
    rec.priority = static_cast<std::int32_t>(impl_->records.size());
    rec.handler = std::move(handler);
    impl_->records.emplace(id, std::move(rec));
    impl_->reconcileTierLocked();
    return id;
}

std::uint64_t EventHub::registerCustomEvent(std::int32_t code,
                                            std::function<bool()> predicate,
                                            EventHandler handler) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    std::uint64_t id = impl_->nextId();
    EventRecord rec;
    rec.id = id;
    rec.code = code;
    rec.priority = static_cast<std::int32_t>(impl_->records.size());
    rec.predicate = std::move(predicate);
    rec.handler = std::move(handler);
    impl_->records.emplace(id, std::move(rec));
    impl_->reconcileTierLocked();
    return id;
}

void EventHub::subscribe(std::uint64_t id, EventHandler handler) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    auto it = impl_->records.find(id);
    if (it == impl_->records.end() || it->second.removed) return;
    // 单独订阅：叠加到记录处理器（禁用状态下仍可收到）。
    auto base = std::move(it->second.handler);
    it->second.handler = [base, handler](const Message& m) {
        if (base) base(m);
        if (handler) handler(m);
    };
}

void EventHub::subscribeWildcard(EventHandler handler) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    impl_->wildcardHandlers.push_back(std::move(handler));
}

bool EventHub::disableEvent(std::uint64_t id) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    auto it = impl_->records.find(id);
    if (it == impl_->records.end() || it->second.removed) return false;
    it->second.disabled = true;
    return true;
}

bool EventHub::enableEvent(std::uint64_t id) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    auto it = impl_->records.find(id);
    if (it == impl_->records.end() || it->second.removed) return false;
    it->second.disabled = false;
    return true;
}

bool EventHub::removeEvent(std::uint64_t id) {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    auto it = impl_->records.find(id);
    if (it == impl_->records.end()) return false;
    // 索引占位保留，但 tick 函数清空；不可恢复，只能重新 register。
    it->second.handler = nullptr;
    it->second.predicate = nullptr;
    it->second.removed = true;
    return true;
}

void EventHub::tick() {
    std::lock_guard<std::mutex> lk(impl_->mtx);

    // 收集就绪记录：未删除、未禁用；自定义事件需谓词返回 true。
    std::vector<EventRecord*> ready;
    for (auto& kv : impl_->records) {
        EventRecord& rec = kv.second;
        if (rec.removed) continue;
        if (rec.predicate && !rec.predicate()) continue;
        ready.push_back(&rec);
    }

    // 按下标优先级升序（越小越先派发）。
    std::sort(ready.begin(), ready.end(),
              [](const EventRecord* a, const EventRecord* b) { return a->priority < b->priority; });

    Message empty;
    empty.type = EventType::None;

    for (EventRecord* rec : ready) {
        // 单独绑定函数（即使禁用也调用；禁用只影响通配订阅）。
        if (rec->handler) rec->handler(empty);
        // 通配订阅：跳过禁用事件。
        if (!rec->disabled) {
            for (auto& w : impl_->wildcardHandlers) {
                if (w) w(empty);
            }
        }
    }
}

EventTier EventHub::tier() const {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    return impl_->tier;
}

std::size_t EventHub::count() const {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    return impl_->records.size();
}

std::size_t EventHub::capacity() const {
    std::lock_guard<std::mutex> lk(impl_->mtx);
    switch (impl_->tier) {
        case EventTier::StateMachine: return 1;
        case EventTier::EventSlot:    return EVENT_SLOT_CAPACITY;
        case EventTier::EventPool:    return static_cast<std::size_t>(EVENT_POOL_MAX);
    }
    return 0;
}

} // namespace pyrect3d
