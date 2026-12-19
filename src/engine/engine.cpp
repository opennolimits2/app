#include "engine/engine.hpp"

#include "engine/allege.hpp"
#include "engine/benaphore.hpp"
#include "engine/benaphore_guard.hpp"
#include "engine/deferred_light_state_bit_clearing.hpp"
#include "engine/enable_state_bit_octree_iterator.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/engine_option.hpp"
#include "engine/entity.hpp"
#include "engine/game_object.hpp"
#include "engine/light.hpp"
#include "engine/light_bounding_object.hpp"
#include "engine/light_game_object.hpp"
#include "engine/octree.hpp"
#include "engine/octree_iterator.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/plane_test_intersection_object.hpp"
#include "engine/ref_object.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/unset_state_bit_for_affected_light_octree_iterator.hpp"
#include "engine/unset_state_bit_octree_iterator.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
std::uint8_t updating_objects = 0;
constexpr auto WAVE_VECTOR_SCALE = Vector4<float>{.x = 0.006f, .y = 0.006f, .z = 0.1016f, .w = 0.055f};

}

void update_wind_animation(bool frozen) {
    if (frozen) {
        return;
    }
    auto const* timing = &engine_time();
    previous_shader_time = shader_time;
    shader_time = timing->frame_end_wrapped_time;
    auto const step = static_cast<float>(timing->frame_duration * static_cast<double>(timing->time_factor));
    previous_wind_time = wind_time();
    wind_time() = TimeService::wrap_time(static_cast<double>(wind_time()), static_cast<double>(wind_speed() * step));
    auto const half_step = step * 0.5f;
    auto const sway_speed = wind_speed() * 0.5f;
    auto const sway = half_step * std::max(sway_speed, 0.5f);
    auto const flutter = half_step * std::clamp(sway_speed, 0.5f, 2.5f);
    auto& phases = wind_wave_phases();
    previous_wind_wave_phases = phases;
    phases.x = TimeService::wrap_time(static_cast<double>(phases.x), static_cast<double>(sway * 0.21f));
    phases.y = TimeService::wrap_time(static_cast<double>(phases.y), static_cast<double>(sway));
    phases.z = TimeService::wrap_time(static_cast<double>(phases.z), static_cast<double>(sway * 2.53f));
    phases.w = TimeService::wrap_time(static_cast<double>(phases.w), static_cast<double>(flutter * 5.7f));
    auto const& direction = wind_direction();
    auto const speed = wind_speed();
    wind_wave_vector() = {
        .x = direction.x * WAVE_VECTOR_SCALE.x,
        .y = direction.y * WAVE_VECTOR_SCALE.y,
        .z = speed * WAVE_VECTOR_SCALE.z,
        .w = speed * WAVE_VECTOR_SCALE.w,
    };
}

void reset_wind_animation() {
    wind_wave_vector() = {};
    wind_wave_phases() = {};
    previous_wind_wave_phases = {};
    wind_speed() = 0;
    wind_time() = 0;
    previous_wind_time = 0;
    wind_direction() = {};
    wind_secondary_direction() = {};
    shader_time = 0;
    previous_shader_time = 0;
}

void tick_entities(TickEntityData const& data) {
    auto& ticking = ticking_entities;
    if (ticking) {
        Tools::intern_error("recursive tickEntities call");
    }
    ticking = true;
    for (auto* entity : tick_entities_registry()) {
        entity->tick(&data);
    }
    auto const& parallel_entities = parallel_tick_entities_registry();
    auto* first = parallel_entities.data();
    auto remaining = parallel_entities.size();
    if (remaining != 0) {
        ParallelOptions const options = {.thread_count = engine_thread_count, .priority = parallel_priority()};
        constexpr std::size_t BATCH_LIMIT = 0x7ffffffe;
        auto previous = remaining;
        do {
            auto const batch = remaining < BATCH_LIMIT ? remaining : BATCH_LIMIT;
            auto* const batch_entities = first;
            ParallelRangeBody const body = [&data, batch_entities](std::int32_t begin, std::int32_t end) {
                for (auto index = begin; index < end; ++index) {
                    batch_entities[index]->tick_in_parallel(&data);
                }
            };
            options.parallel_for(0, static_cast<std::int32_t>(batch), body);
            first += batch;
            previous = remaining;
            remaining -= batch;
        } while (previous > BATCH_LIMIT);
    }
    ticking = false;
}

namespace {
template <typename Element>
void swap_erase(std::vector<Element>& elements, Element const& element) {
    auto found = std::find(elements.begin(), elements.end(), element);
    if (found == elements.end()) {
        return;
    }
    if (found + 1 != elements.end()) {
        *found = elements.back();
    }
    elements.pop_back();
}
}

void insert_tick_entity(std::vector<Entity*>& sequential, std::vector<Entity*>& parallel, Entity* entity, bool parallel_tick) {
    if (std::find(sequential.begin(), sequential.end(), entity) != sequential.end()) {
        return;
    }
    auto const found = std::find(parallel.begin(), parallel.end(), entity);
    if (found == parallel.end()) {
        if (parallel_tick) {
            parallel.push_back(entity);
            return;
        }
        sequential.push_back(entity);
        return;
    }
    if (parallel_tick) {
        return;
    }
    if (found + 1 != parallel.end()) {
        *found = parallel.back();
    }
    parallel.pop_back();
    sequential.push_back(entity);
}

void erase_tick_entity(std::vector<Entity*>& sequential, std::vector<Entity*>& parallel, Entity* entity) {
    swap_erase(sequential, entity);
    swap_erase(parallel, entity);
}

void insert_level_of_detail_fade(std::vector<LevelOfDetailFade>& fades, GameObject* object) {
    for (auto& fade : fades) {
        if (fade.object == object) {
            ++fade.references;
            return;
        }
    }
    for (auto& fade : fades) {
        if (fade.object == nullptr) {
            fade = {.object = object, .references = 1};
            return;
        }
    }
    fades.push_back({.object = object, .references = 1});
}

void erase_level_of_detail_fade(std::vector<LevelOfDetailFade>& fades, GameObject* object) {
    for (auto& fade : fades) {
        if (fade.object == object) {
            --fade.references;
            if (fade.references == 0) {
                fade.object = nullptr;
            }
            return;
        }
    }
}

void register_tick_entity(Entity* entity, bool parallel_tick) {
    BenaphoreGuard const guard{entity_registry_lock()};
    if (ticking_entities) {
        Tools::intern_error("registerOnTickEntity called while ticking objects");
    }
    insert_tick_entity(tick_entities_registry(), parallel_tick_entities_registry(), entity, parallel_tick);
}

void unregister_tick_entity(Entity* entity) {
    BenaphoreGuard const guard{entity_registry_lock()};
    if (ticking_entities) {
        Tools::intern_error("unregisterOnTickEntity called while ticking objects");
    }
    erase_tick_entity(tick_entities_registry(), parallel_tick_entities_registry(), entity);
}

void register_level_of_detail_fade(GameObject* object) {
    if (object == nullptr) {
        return;
    }
    BenaphoreGuard const guard{entity_registry_lock()};
    if (updating_objects == 1) {
        Tools::intern_error("registerOnLODFade called while updating objects");
    }
    insert_level_of_detail_fade(level_of_detail_fades(), object);
}

void GameObject::unregister_level_of_detail_fade() {
    BenaphoreGuard const guard{entity_registry_lock()};
    if (updating_objects == 1) {
        Tools::intern_error("unregisterOnLODFade called while updating objects");
    }
    erase_level_of_detail_fade(level_of_detail_fades(), this);
}

bool advance_level_of_detail_fades(float seconds) {
    BenaphoreGuard const guard{entity_registry_lock()};
    updating_objects = 1;
    auto any_object = false;
    for (auto& fade : level_of_detail_fades()) {
        if (fade.object == nullptr) {
            continue;
        }
        if (fade.object->advance_level_of_detail_fade(seconds)) {
            --fade.references;
            if (fade.references == 0) {
                fade.object = nullptr;
            }
        }
        any_object = true;
    }
    updating_objects = 0;
    return any_object;
}

void insert_entity(std::vector<IntrusivePointer<Entity>>& registered, std::size_t& size, std::size_t& free_slots, Entity* entity) {
    if (free_slots != 0) {
        for (std::size_t index = 1; index < size; ++index) {
            if (registered[index] != nullptr) {
                continue;
            }
            registered[index] = IntrusivePointer<Entity>::retained(entity);
            entity->entity_id = static_cast<std::int32_t>(index);
            --free_slots;
            return;
        }
        Tools::intern_error("invalid free entity state");
    }
    auto const id = size;
    if (id > UINT32_MAX) {
        throw_runtime_exception("Out of memory: Too many entity objects");
    }
    registered.push_back(IntrusivePointer<Entity>::retained(entity));
    size = id + 1;
    ASSERT(size == registered.size());
    entity->entity_id = static_cast<std::int32_t>(id);
}

IntrusivePointer<Entity> erase_entity(std::vector<IntrusivePointer<Entity>>& registered, std::size_t& size, std::size_t& free_slots, Entity* entity,
                                      std::uint32_t id) {
    ASSERT(size == registered.size());
    if (size <= id || registered[id].get() != entity) {
        return {};
    }
    if (std::atomic_ref{entity->reference_count}.load(std::memory_order_acquire) != 1) {
        return {};
    }
    auto registry_reference = std::exchange(registered[id], {});
    ++free_slots;
    if (size != static_cast<std::uint32_t>(id + 1) || size < 2) {
        return registry_reference;
    }
    do {
        if (registered.back() != nullptr) {
            return registry_reference;
        }
        registered.pop_back();
        --size;
        --free_slots;
    } while (size > 1);
    return registry_reference;
}

std::uint32_t entity_id_for_name(std::string const& name) {
    std::string current;
    BenaphoreGuard const guard{entity_id_lock()};
    for (std::size_t index = 1; index < entities_size; ++index) {
        auto* const entity = entities()[index].get();
        if (entity == nullptr) {
            continue;
        }
        if (!entity->name(&current)) {
            continue;
        }
        if (current == name) {
            return static_cast<std::uint32_t>(entity->entity_id);
        }
    }
    return 0;
}

void entity_ids_for_name(char const* name, std::vector<std::uint32_t>& ids) {
    ids.clear();
    std::string current;
    BenaphoreGuard const guard{entity_id_lock()};
    for (std::size_t index = 1; index < entities_size; ++index) {
        auto* const entity = entities()[index].get();
        if (entity == nullptr) {
            continue;
        }
        if (!entity->name(&current)) {
            continue;
        }
        if (current == name) {
            ids.push_back(static_cast<std::uint32_t>(entity->entity_id));
        }
    }
}

Entity* entity_at_identifier(std::uint32_t identifier) {
    BenaphoreGuard const guard{entity_id_lock()};
    if (entities_size <= identifier) {
        return nullptr;
    }
    return entities()[identifier].get();
}

Octree* light_octree() {
    return light_octree_storage().get();
}

namespace {
constexpr std::uint8_t affected_light_octree_flag = 0x1;
constexpr std::int32_t NO_SHADOW_SLOT = -1;

DeferredLightStateBitClearing* active_deferred_light_state_bit_clearing = nullptr;

bool receives_affected_light_state_bits(GameObject const* object) {
    return (object->flags & (GameObjectFlag::receives_light_state_bits | GameObjectFlag::unaffected_by_lights)) == GameObjectFlag::receives_light_state_bits;
}

void accept_in_affected_light_octrees(OctreeIterator* iterator) {
    auto& registered = octrees();
    for (auto position = registered.end(); position != registered.begin();) {
        auto* const octree = *--position;
        if ((octree->flags & affected_light_octree_flag) != 0) {
            octree->root->accept(iterator);
        }
    }
}

struct UnsetStateBitsForAffectedLightsOctreeIterator : OctreeIterator {
    std::vector<std::uint64_t> const& state_bit_words;

    explicit UnsetStateBitsForAffectedLightsOctreeIterator(std::vector<std::uint64_t> const& state_bit_words) : state_bit_words(state_bit_words) {}

    bool accepts(GameObject* object) override {
        return receives_affected_light_state_bits(object);
    }

    void apply(GameObject* object) override {
        auto& bits = object->engine_state_bits;
        auto const word_count = std::min<std::size_t>(bits.word_count(), state_bit_words.size());
        for (std::size_t index = 0; index < word_count; ++index) {
            auto cleared = state_bit_words[index];
            if ((index + 1) * 64 > bits.bit_count) {
                cleared &= (std::uint64_t{1} << (bits.bit_count & 63)) - 1;
            }
            bits.words[index] &= ~cleared;
        }
    }
};
}

DeferredLightStateBitClearing::DeferredLightStateBitClearing() : previous(active_deferred_light_state_bit_clearing) {
    active_deferred_light_state_bit_clearing = this;
}

DeferredLightStateBitClearing::~DeferredLightStateBitClearing() {
    ASSERT(active_deferred_light_state_bit_clearing == this);
    active_deferred_light_state_bit_clearing = previous;
    if (state_bit_words.empty()) {
        return;
    }
    UnsetStateBitsForAffectedLightsOctreeIterator iterator(state_bit_words);
    accept_in_affected_light_octrees(&iterator);
}

namespace {
void attach_light_game_object(LightEntity* light) {
    ASSERT(light->owner_light_game_object == nullptr);
    IntrusivePointer<LightGameObject> const created(new LightGameObject());
    AxisAlignedBoundingBox box;
    if (light->bounding_object.get_bounds(&box)) {
        auto& object = *created;
        object.flags = (object.flags & ~bounds_state_flags) | GameObjectFlag::renderable | GameObjectFlag::world_changed;
        object.local_bounding_box = {
            .center = box.center,
            .half_extents = box.half_extents,
            .axes = {{{.x = 1, .y = 0, .z = 0}, {.x = 0, .y = 1, .z = 0}, {.x = 0, .y = 0, .z = 1}}},
        };
        object.update_hierarchy(false, false, 0);
        if (created->light.get() != light) {
            created->light = IntrusivePointer<LightEntity>::retained(light);
        }
        light->owner_light_game_object = created.get();
        light_octree_storage()->insert(&object);
        light->projector_dirty = false;
    }
}
}

void add_light(LightEntity* light) {
    ASSERT(!in_render);
    ASSERT(active_deferred_light_state_bit_clearing == nullptr);
    ASSERT(light->index == 0xffffffff);
    auto& lists = light_entity_lists();
    lists[0].push_back(IntrusivePointer<LightEntity>::retained(light));
    if (light->without_state_bit) {
        return;
    }
    light->allocate_state_bit();
    auto& lights_with_state_bits = lists[1];
    ASSERT(lights_with_state_bits.size() < std::size_t(INT32_MAX));
    lights_with_state_bits.push_back(IntrusivePointer<LightEntity>::retained(light));
    if (light->type == LightType::directional) {
        lists[2].push_back(IntrusivePointer<LightEntity>::retained(light));
        return;
    }
    attach_light_game_object(light);
}

void remove_light(LightEntity* light) {
    ASSERT(!in_render);
    auto const state_bit = static_cast<std::int32_t>(light->index);
    auto& lists = light_entity_lists();
    if (state_bit != -1) {
        if (auto* const owner = light->owner_light_game_object) {
            auto* const octree = owner->query_octree();
            ASSERT(light_octree_storage().get() == octree);
            octree->remove(owner);
            light->owner_light_game_object = nullptr;
        }
        auto& lights_with_state_bits = lists[1];
        auto const found = std::ranges::find(lights_with_state_bits, light, &IntrusivePointer<LightEntity>::get);
        if (found != lights_with_state_bits.end()) {
            auto state_bit_reference = std::move(*found);
            lights_with_state_bits.erase(found);
            if (auto* const deferred = active_deferred_light_state_bit_clearing) {
                auto const word = static_cast<std::size_t>(state_bit) >> 6;
                if (deferred->state_bit_words.size() <= word) {
                    deferred->state_bit_words.resize(word + 1);
                }
                deferred->state_bit_words[word] |= std::uint64_t{1} << (state_bit & 63);
            } else {
                UnsetStateBitForAffectedLightOctreeIterator iterator(state_bit);
                accept_in_affected_light_octrees(&iterator);
            }
            light->release_state_bit();
            state_bit_reference.reset();
        }
    }
    auto& directional_lights = lists[2];
    auto const directional = std::ranges::find(directional_lights, light, &IntrusivePointer<LightEntity>::get);
    if (directional != directional_lights.end()) {
        auto const directional_reference = std::exchange(*directional, std::move(directional_lights.back()));
        directional_lights.pop_back();
    }
    auto& all_lights = lists[0];
    auto const registered_light = std::ranges::find(all_lights, light, &IntrusivePointer<LightEntity>::get);
    ASSERT(registered_light != all_lights.end());
    auto registered_reference = std::exchange(*registered_light, std::move(all_lights.back()));
    all_lights.pop_back();
    light->shadow_slot = NO_SHADOW_SLOT;
    registered_reference.reset();
}

bool UnsetStateBitForAffectedLightOctreeIterator::accepts(GameObject* object) {
    return receives_affected_light_state_bits(object);
}

void apply_water_lighting(Vector3<float> const* color, Vector4<float> const* direction, float strength) {
    ASSERT(!in_render);
    auto* water = water_cutout_switch.get();
    auto const changed = direction->x != water->plane.normal.x || direction->y != water->plane.normal.y ||
                         direction->z != water->plane.normal.z || direction->w != water->plane.offset;
    if (changed && static_cast<std::int32_t>(water->index) >= 0) {
        auto const state_bit = static_cast<std::int32_t>(water->index);
        UnsetStateBitOctreeIterator unset(state_bit, 1);
        scene_octree()->root->accept(&unset);
        secondary_octree()->root->accept(&unset);
        PlaneTestIntersectionObject const bounds(*direction, PlaneSideTest::side_not_negative);
        EnableStateBitOctreeIterator enable(state_bit, 1);
        scene_octree()->root->visit(&bounds, false, &enable);
        secondary_octree()->root->visit(&bounds, false, &enable);
        water = water_cutout_switch.get();
        water->plane = {.normal = {.x = direction->x, .y = direction->y, .z = direction->z}, .offset = direction->w};
        water = water_cutout_switch.get();
    }
    water->water_light = {.x = color->x, .y = color->y, .z = color->z, .w = strength};
}

std::vector<Octree*>& octrees() {
    static std::vector<Octree*> registered_octrees;
    return registered_octrees;
}

float& wind_time() {
    static float time = 0.0f;
    return time;
}

float& wind_speed() {
    static float speed = 1.0f;
    return speed;
}

Vector2<float>& wind_direction() {
    static Vector2<float> direction = {.x = 1.0f, .y = 1.0f};
    return direction;
}

Vector2<float>& wind_secondary_direction() {
    static Vector2<float> direction = {};
    return direction;
}

Vector2<float>& wind_offset() {
    static Vector2<float> offset = {};
    return offset;
}

Vector4<float>& wind_wave_phases() {
    static Vector4<float> phases = {};
    return phases;
}

Vector4<float>& wind_wave_vector() {
    static Vector4<float> vector = {};
    return vector;
}

std::vector<IntrusivePointer<Entity>>& entities() {
    static std::vector<IntrusivePointer<Entity>> registered_entities;
    return registered_entities;
}

std::vector<Entity*>& tick_entities_registry() {
    static std::vector<Entity*> registry;
    return registry;
}

std::vector<Entity*>& parallel_tick_entities_registry() {
    static std::vector<Entity*> registry;
    return registry;
}

Benaphore& entity_id_lock() {
    static Benaphore lock;
    return lock;
}

Benaphore& entity_registry_lock() {
    static Benaphore lock;
    return lock;
}

std::vector<LevelOfDetailFade>& level_of_detail_fades() {
    static std::vector<LevelOfDetailFade> fades;
    return fades;
}

std::unique_ptr<Octree>& light_octree_storage() {
    static std::unique_ptr<Octree> octree;
    return octree;
}

std::array<std::vector<IntrusivePointer<LightEntity>>, 3>& light_entity_lists() {
    static std::array<std::vector<IntrusivePointer<LightEntity>>, 3> lists;
    return lists;
}

std::vector<IntrusivePointer<LightEntity>>& registered_lights() {
    return light_entity_lists()[2];
}
}
