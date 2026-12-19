#include "engine/shadow_reset.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/engine_option.hpp"
#include "engine/entity.hpp"
#include "engine/ground_fog_state.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/light.hpp"
#include "engine/memory_pool.hpp"
#include "engine/ground_fog_state.hpp"
#include "engine/perspective_shadow_map_manager.hpp"
#include "engine/render_options.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/thread.hpp"
#include "engine/transparent_entry.hpp"
#include "engine/transparent_processing.hpp"
#include "engine/transparent_queue.hpp"
#include "engine/water_render_helper.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
namespace {
void append_switched_light(std::vector<SwitchedLightEntry>& entries, SwitchedLightEntry*& cursor, LightEntity* light) {
    if (cursor == entries.data() + entries.size()) {
        auto const position = cursor - entries.data();
        entries.push_back({.light = light, .fade = light->fade});
        cursor = entries.data() + position;
    } else {
        cursor->light = light;
        cursor->fade = light->fade;
    }
    ++cursor;
}

void render_applied_light_groups() {
    auto const& applied = applied_render_state_switch_bits();
    auto& groups = switched_light_groups();
    std::array cursors = {groups[0].data(), groups[1].data(), groups[2].data()};
    auto const bit_count = applied.bit_count;
    for (std::uint64_t index = 0; index != bit_count; ++index) {
        if (((applied.words[index >> 6] >> (index & 63)) & 1) == 0) {
            continue;
        }
        auto* const render_switch = render_state_switch_registry().data()[index];
        if (render_switch == nullptr) {
            continue;
        }
        auto* const light = static_cast<LightEntity*>(const_cast<void*>(
            render_switch->query_interface(light_entity_identifier())));
        if (light == nullptr || !light->directional) {
            continue;
        }
        if (light->type != LightType::spot) {
            append_switched_light(groups[0], cursors[0], light);
            continue;
        }
        if (spot_light_shadows_active && light->casts_shadows) {
            append_switched_light(groups[1], cursors[1], light);
            continue;
        }
        if (light->cookie_texture == nullptr) {
            append_switched_light(groups[0], cursors[0], light);
            continue;
        }
        append_switched_light(groups[2], cursors[2], light);
    }
    render_switched_light_groups(groups[0].data(), cursors[0], groups[1].data(), cursors[1], groups[2].data(), cursors[2]);
}

void apply_water_cutout_switch() {
    auto const* const render_switch = water_cutout_switch.get();
    auto const index = render_switch->index;
    auto const& applied = applied_render_state_switch_bits();
    if (applied.bit_count <= index || ((applied.words[index >> 6] >> (index & 63)) & 1) == 0) {
        pop_water_depth_state();
        return;
    }
    std::array<Vector4<float>, 3> state;
    auto const& light = render_switch->water_light;
    Vector3<float> const position = {.x = light.x, .y = light.y, .z = light.z};
    compute_ground_fog_state(&position, &render_switch->plane, light.w, &state);
    push_water_depth_state(&state);
}
}

void recreate_water_render_helper() {
    auto& helper = water_render_helper();
    helper.reset();
    helper = std::make_unique<WaterRenderHelper>();
    helper->create_refraction_view();
    helper->create_reflection_view();
}

void start_transparent_processing_worker() {
    auto* const processing = parallel_transparent_processing.get();
    if (processing == nullptr || processing->thread != nullptr) {
        return;
    }
    processing->thread = std::make_unique<Thread>(run_transparent_processing_worker);
    processing->thread->set_priority(ThreadPriority::high);
    processing->thread->start();
}

namespace {
constexpr std::int32_t DEFAULT_TEXTURE_SIZE_DIVISOR = 1;
constexpr std::int32_t DEFAULT_TEXTURE_MINIMUM_SIZE = 0x40;
constexpr float OCTREE_LOOSENESS = 1.5f;
constexpr std::uint8_t scene_octree_flags = 0x13;
constexpr std::uint8_t secondary_octree_flags = 0x23;
constexpr std::uint8_t light_octree_flags = 4;

void clear_engine_lists() {
    pending_render_queue_entries().clear();
    for (auto& queue : transparent_queues()) {
        queue.count = 0;
        queue.items.clear();
    }
}

float largest_world_dimension() {
    auto const& bounds = world_bounds();
    auto const width = bounds.maximum.x - bounds.minimum.x;
    auto const height = bounds.maximum.y - bounds.minimum.y;
    auto const depth = bounds.maximum.z - bounds.minimum.z;
    auto const larger_vertical = height < depth ? depth : height;
    return width < larger_vertical ? larger_vertical : width;
}

void recreate_octrees() {
    auto const root_extent = largest_world_dimension() * 1.001f;
    auto const depth = octree_depth_for_extent(minimum_octree_node_extent,root_extent, OCTREE_LOOSENESS);
    octrees().clear();
    scene_octree() = std::make_unique<Octree>(root_extent, OCTREE_LOOSENESS, depth, scene_octree_flags);
    scene_octree()->register_in_engine();
    secondary_octree() = std::make_unique<Octree>(root_extent, OCTREE_LOOSENESS, depth, secondary_octree_flags);
    secondary_octree()->register_in_engine();
    auto const* const scene = scene_octree().get();
    light_octree_storage() = std::make_unique<Octree>(scene->extent, scene->looseness, scene->depth, light_octree_flags);
}

void recreate_water_cutout_switch() {
    water_cutout_switch.reset(new GroundFogEntity());
}
}

std::uint16_t octree_depth_for_extent(float world_extent, float root_extent, float looseness) {
    std::uint32_t depth = 0;
    while (root_extent * looseness > world_extent) {
        root_extent = root_extent * 0.5f;
        ++depth;
        if (depth == 0xffff) {
            return 0xffff;
        }
    }
    return static_cast<std::uint16_t>(depth);
}

void unregister_render_state_switch(std::int32_t index) {
    ASSERT(index >= 0);
    auto& registry = render_state_switch_registry();
    auto* const slots = registry.data();
    auto const slot = static_cast<std::uint32_t>(index);
    if (slot >= registry.size() || slots[slot] == nullptr) {
        return;
    }
    auto& bits = render_state_switch_bits();
    if (bits.bit_count > slot) {
        auto const mask = std::uint64_t{1} << (slot & 63);
        if ((bits.words[slot >> 6] & mask) != 0) {
            submit_render_queue();
            wait_render_queue();
            bits.words[slot >> 6] &= ~mask;
        }
    }
    slots[slot] = nullptr;
}

void apply_render_state_switches(DynamicBitSet* bit_set) {
    auto const bit_count = bit_set->bit_count;
    if (bit_count == 0) {
        return;
    }
    auto& applied = applied_render_state_switch_bits();
    RenderStateSwitchFlag state_flags{};
    for (std::uint64_t index = 0; index != bit_count; ++index) {
        auto const word = index >> 6;
        auto const mask = std::uint64_t{1} << (index & 63);
        if ((bit_set->words[word] & mask) == 0) {
            continue;
        }
        std::uint64_t toggled = 1;
        if (index >= applied.bit_count) {
            applied.resize(static_cast<std::uint32_t>(index + 1));
        } else {
            toggled = (applied.words[word] & mask) == 0;
        }
        auto& applied_word = applied.words[word];
        applied_word = (applied_word & ~mask) | (toggled << (index & 63));
        state_flags |= render_state_switch_registry().data()[index]->state_flags;
    }
    if (has_flag(state_flags, RenderStateSwitchFlag::light_groups)) {
        render_applied_light_groups();
    }
    if (has_flag(state_flags, RenderStateSwitchFlag::water_cutout)) {
        apply_water_cutout_switch();
    }
}

void destroy_shadows() {
    texture_size_divisor_value() = DEFAULT_TEXTURE_SIZE_DIVISOR;
    texture_minimum_size_value() = DEFAULT_TEXTURE_MINIMUM_SIZE;
    texture_anisotropy_value() = 0;
    texture_compression_mode() = TextureCompressionMode::enabled_by_default;
    clear_engine_lists();
    recreate_octrees();
    for (auto* const list : {&light_entity_lists()[1], &light_entity_lists()[0], &light_entity_lists()[2]}) {
        list->clear();
    }
    recreate_water_cutout_switch();
    water_render_helper().reset();
    RenderOptions::instance().water_rendering = false;
    RenderOptions::instance().water_reflection = false;
    PerspectiveShadowMapManager::destroy_instance();
    shadows_available_option = false;
    spot_light_shadows_option = false;
    shadow_quality_value() = 0;
    dynamic_draw_helper_owner().reset();
    current_dynamic_draw_helper = nullptr;
    z_feather_option = false;
    start_transparent_processing_worker();
    release_memory_pools();
}
}

namespace engine {
DynamicBitSet& render_state_switch_bits() {
    return render_state_switch_bit_sets()[2];
}

DynamicBitSet& applied_render_state_switch_bits() {
    return render_state_switch_bit_sets()[0];
}

void const* light_entity_identifier() {
    static constexpr std::byte IDENTIFIER{};
    return &IDENTIFIER;
}

std::array<std::vector<SwitchedLightEntry>, 3>& switched_light_groups() {
    static std::array<std::vector<SwitchedLightEntry>, 3> groups;
    return groups;
}

std::vector<EntityWithStateBit*>& render_state_switch_registry() {
    static std::vector<EntityWithStateBit*> registry;
    return registry;
}
}
