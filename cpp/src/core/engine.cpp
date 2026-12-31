// ============================================================
//  PyRecT3D — engine.cpp
//  引擎上下文实现：窗口、消息循环调度、输入状态、外部接管
// ============================================================
#include <PyRecT3D/core.h>
#include "core/platform/platform_private.h"
#include <chrono>
#include <cmath>
#include <cstring>
#include <thread>
#include <unordered_map>

namespace pyrect3d {

// ---------- InputState ----------
bool InputState::isDown(Key k) const {
    if (k == Key::Unknown || k == Key::Count || k == Key::AltF4) return false;
    int idx = static_cast<int>(k);
    if (idx < 0 || idx >= static_cast<int>(Key::Count)) return false;
    return keys[idx];
}

// ---------- Engine ----------
struct Engine::Impl {
    PlatformImpl* platform = nullptr;
    InputState state;
    FrameCallback frameCb;
    bool running = false;
    bool closeRequested = false;
    std::chrono::steady_clock::time_point lastFrame{};
};

Engine::Engine() : impl_(new Impl()) {}
Engine::~Engine() { shutdown(); delete impl_; }

bool Engine::init(int width, int height, const std::string& title, void* nativeWindow) {
    if (impl_->platform) return true;
    impl_->platform = createPlatform();
    if (!impl_->platform) return false;
    if (!impl_->platform->createWindow(width, height, title, nativeWindow)) {
        delete impl_->platform; impl_->platform = nullptr;
        return false;
    }
    impl_->running = true;
    impl_->closeRequested = false;
    impl_->lastFrame = std::chrono::steady_clock::now();
    return true;
}

void Engine::shutdown() {
    if (impl_->platform) { impl_->platform->destroyWindow(); delete impl_->platform; impl_->platform = nullptr; }
    impl_->running = false;
}

int Engine::run() {
    if (!impl_->platform) return -1;
    impl_->running = true;
    while (impl_->running && !impl_->closeRequested) {
        if (!pump()) break;
        if (impl_->platform) impl_->platform->swapBuffers();
        // 没有 vsync 的软件回退路径：限制到约 60 FPS，避免空转吃满 CPU
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return 0;
}

bool Engine::pump() {
    if (!impl_->platform) return false;

    // 刷新输入
    impl_->platform->pump(impl_->state);

    // 平台层关闭请求（窗口关闭按钮 / Alt+F4 / WM_DELETE_WINDOW）
    if (impl_->platform->closeRequested()) impl_->closeRequested = true;

    // 关闭请求（外部 requestClose 或平台关闭消息）
    if (impl_->closeRequested) return false;

    // 调用外部接管帧回调
    if (impl_->frameCb) {
        auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - impl_->lastFrame).count();
        impl_->lastFrame = now;
        if (dt <= 0.0) dt = 1.0 / 60.0;
        if (dt > 0.25) dt = 0.25;   // 卡顿时钳位，避免一步跨太大
        impl_->frameCb(impl_->state, dt);
    }
    return true;
}

void Engine::requestClose() { impl_->closeRequested = true; }

void Engine::swapBuffers() {
    if (impl_->platform) impl_->platform->swapBuffers();
}

void Engine::setFrameCallback(FrameCallback cb) { impl_->frameCb = std::move(cb); }

const InputState& Engine::input() const { return impl_->state; }

void Engine::lockMouse(bool locked) {
    if (impl_->platform) impl_->platform->lockMouse(locked);
}

void* Engine::nativeHandle() const {
    return impl_->platform ? impl_->platform->nativeHandle() : nullptr;
}

bool Engine::makeCurrent() {
    return impl_->platform ? impl_->platform->makeCurrent() : false;
}

void Engine::clientSize(int& w, int& h) const {
    if (impl_->platform) impl_->platform->clientSize(w, h);
}

void Engine::setTitle(const std::string& title) {
    if (impl_->platform) impl_->platform->setTitle(title);
}

// ---------- Entity ----------
struct Entity::Impl {
    Vec3 position, scale{1,1,1}, rotation;
};

Entity::Entity(std::int64_t id) : id_(id), impl_(new Impl()) {}
Entity::~Entity() { delete impl_; }
void Entity::setPosition(const Vec3& p) { impl_->position = p; }
Vec3 Entity::position() const { return impl_->position; }
void Entity::setScale(const Vec3& s) { impl_->scale = s; }
Vec3 Entity::scale() const { return impl_->scale; }
void Entity::setRotation(const Vec3& eulerDeg) { impl_->rotation = eulerDeg; }
Vec3 Entity::rotation() const { return impl_->rotation; }

AABB Entity::bounds() const {
    Vec3 half = Vec3(impl_->scale.x * 0.5f, impl_->scale.y * 0.5f, impl_->scale.z * 0.5f);
    if (half.x < 0) half.x = -half.x;
    if (half.y < 0) half.y = -half.y;
    if (half.z < 0) half.z = -half.z;
    return AABB(impl_->position - half, impl_->position + half);
}

// ---------- Scene ----------
struct Scene::Impl {
    // owned=true 表示由 Scene 负责 delete（克隆/召唤创建出来的实体）
    // owned=false 表示外部传入的实体（栈上对象或由调用方管理生命周期的对象）
    struct Item { Entity* ptr; bool owned; };
    std::unordered_map<std::int64_t, Item> entities;
    std::int64_t nextId = 1;
};

Scene::Scene() : impl_(new Impl()) {}
Scene::~Scene() {
    for (auto& kv : impl_->entities) if (kv.second.owned) delete kv.second.ptr;
    delete impl_;
}

std::int64_t Scene::addEntity(Entity* e) {
    if (!e) return -1;
    std::int64_t id = impl_->nextId++;
    impl_->entities[id] = { e, false };
    return id;
}

void Scene::removeEntity(std::int64_t id) {
    auto it = impl_->entities.find(id);
    if (it == impl_->entities.end()) return;
    if (it->second.owned) delete it->second.ptr;
    impl_->entities.erase(it);
}

Entity* Scene::getEntity(std::int64_t id) {
    auto it = impl_->entities.find(id);
    return it == impl_->entities.end() ? nullptr : it->second.ptr;
}

// 克隆：拷贝场上现有实体当前状态（位置 / 旋转 / 缩放）
std::int64_t Scene::cloneEntity(std::int64_t id) {
    Entity* src = getEntity(id);
    if (!src) return -1;
    Entity* dst = new Entity(0);
    dst->setPosition(src->position());
    dst->setScale(src->scale());
    dst->setRotation(src->rotation());
    std::int64_t nid = impl_->nextId++;
    impl_->entities[nid] = { dst, true };
    return nid;
}

// 召唤：以模板实体的缩放入参、给定位置新建实例
std::int64_t Scene::summonEntity(std::int64_t prototypeId, const Vec3& position) {
    Entity* proto = getEntity(prototypeId);
    Vec3 scaleRef = proto ? proto->scale() : Vec3(1, 1, 1);
    Entity* dst = new Entity(0);
    dst->setPosition(position);
    dst->setScale(scaleRef);
    std::int64_t nid = impl_->nextId++;
    impl_->entities[nid] = { dst, true };
    return nid;
}

std::size_t Scene::entityCount() const { return impl_->entities.size(); }

void Scene::forEach(const std::function<void(std::int64_t, Entity&)>& fn) const {
    for (auto& kv : impl_->entities) fn(kv.first, *kv.second.ptr);
}

namespace {

// 根据 AABB 包围盒与命中点计算表面法线（取命中的最近一个面）
Vec3 boxNormalAt(const AABB& b, const Vec3& p) {
    const float eps = 1e-4f;
    Vec3 c = (b.min + b.max) * 0.5f;
    Vec3 ext = (b.max - b.min) * 0.5f;
    float dx = (ext.x - std::abs(p.x - c.x));
    float dy = (ext.y - std::abs(p.y - c.y));
    float dz = (ext.z - std::abs(p.z - c.z));
    if (dx <= dy && dx <= dz) return Vec3(p.x < c.x ? -1.f : 1.f, 0, 0);
    if (dy <= dx && dy <= dz) return Vec3(0, p.y < c.y ? -1.f : 1.f, 0);
    (void)eps;
    return Vec3(0, 0, p.z < c.z ? -1.f : 1.f);
}

} // namespace

RaycastHit Scene::raycast(const Ray& ray) {
    RaycastHit best;
    float bestT = 1e30f;
    for (auto& kv : impl_->entities) {
        const Entity& e = *kv.second.ptr;
        AABB box = e.bounds();
        float tNear, tFar;
        if (!box.intersect(ray, tNear, tFar)) continue;
        float t = (tNear > 0.f) ? tNear : tFar;   // 起点在盒内时 tNear<0，取 tFar
        if (t < 0.f) continue;
        if (t < bestT) {
            bestT = t;
            best.hit = true;
            best.distance = t;
            best.point = ray.origin + ray.direction * t;
            best.normal = boxNormalAt(box, best.point);
            best.entityId = kv.first;
        }
    }
    return best;
}

} // namespace pyrect3d
