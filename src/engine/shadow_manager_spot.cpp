#include "engine/perspective_shadow_map_manager.hpp"

#include "engine/engine.hpp"
#include "engine/game_object.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/light.hpp"
#include "engine/fog.hpp"
#include "engine/light_bounding_object.hpp"
#include "engine/main_view.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_layer_filter.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/render_targets.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/shadow_manager.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr std::size_t SPOT_ORDER_CAPACITY = 18;

constexpr std::int32_t MAXIMUM_UPDATES_PER_FRAME = 5;
constexpr std::uint32_t ALL_LAYERS = 0xffffffff;

void copy_shadow_receivers(ShadowCacheEntry& entry, LightEntity const& light) {
    auto* record = entry.records.data();
    for (auto const& item : light.shadow_receivers) {
        record->object = item.object;
        record->level_of_detail = item.level_of_detail;
        record->world_frame = item.object->world_frame;
        ++record;
    }
}

struct SpotShadowOrder {
    PerspectiveShadowMapManager& manager;

    bool operator()(std::int32_t left, std::int32_t right) const {
        auto const& left_entry = manager.spot_cache_entry(left);
        auto const& right_entry = manager.spot_cache_entry(right);
        return left_entry.age + left_entry.visibility_boost > right_entry.age + right_entry.visibility_boost;
    }
};

float light_luminance(LightEntity const& light) {
    return light.color.x * 0.299f + light.color.y * 0.587f + light.color.z * 0.114f;
}
}

SpotShadowChange update_shadow_cache_record(ShadowCacheRecord* record, VisibleObject const* item) {
    auto const* const object = item->object;
    auto const level_of_detail = item->level_of_detail;
    auto const world_frame = object->world_frame;
    auto result = has_flag(object->flags, GameObjectFlag::uses_blend) ? SpotShadowChange::uses_blend : SpotShadowChange{};
    if (record->object != object) {
        result |= SpotShadowChange::object_changed;
        record->object = object;
        record->level_of_detail = level_of_detail;
        record->world_frame = world_frame;
        return result;
    }
    if (record->world_frame != world_frame) {
        result |= SpotShadowChange::world_frame_changed;
        record->level_of_detail = level_of_detail;
        record->world_frame = world_frame;
        return result;
    }
    if (record->level_of_detail != level_of_detail) {
        result |= SpotShadowChange::level_of_detail_changed;
        record->level_of_detail = level_of_detail;
    }
    return result;
}

void render_spot_shadow_maps(RendererContext* context, std::int32_t count, ShadowLightCandidate* candidates, ViewState* view_state, MainView* view) {
    auto& manager = *PerspectiveShadowMapManager::instance();
    manager.begin_spot_shadow_passes(context, view_state);
    std::array<std::int32_t, SPOT_ORDER_CAPACITY> order = {};
    auto const camera = camera_offset();
    for (std::int32_t index = 0; index < count; ++index) {
        order[static_cast<std::size_t>(index)] = index;
        auto& entry = manager.spot_cache_entry(index);
        auto* const light = candidates[index].light;
        entry.visibility_boost = light->first_bounds.contains_point(&camera) ? 5 : 0;
    }
    auto const sorted_end = order.begin() + (count > 0 ? count : 0);
    std::sort(order.begin(), sorted_end, SpotShadowOrder{manager});
    std::int32_t updates = 0;
    for (auto position = order.begin(); position != sorted_end; ++position) {
        auto const index = *position;
        auto& entry = manager.spot_cache_entry(index);
        auto* const light = candidates[index].light;
        auto changes = entry.dirty ? SpotShadowChange::cache_dirty : SpotShadowChange{};
        if (light->entity_id != entry.light_entity_id) {
            entry.light_entity_id = light->entity_id;
            changes |= SpotShadowChange::light_changed;
        }
        std::int32_t increment = 0;
        auto synchronize = true;
        auto const layer_mask = view_state->render_layer_mask;
        if (static_cast<std::int32_t>(layer_mask) != entry.render_layer_mask) {
            entry.render_layer_mask = static_cast<std::int32_t>(layer_mask);
            changes |= SpotShadowChange::layers_changed;
        } else if (changes == SpotShadowChange{}) {
            if (updates < MAXIMUM_UPDATES_PER_FRAME) {
                increment = 1;
            } else {
                entry.age += 1;
                synchronize = false;
            }
        }
        auto count_updates = synchronize;
        if (synchronize) {
            auto const& receivers = light->shadow_receivers;
            auto const receiver_count = receivers.size();
            auto const record_count = entry.records.size();
            if (receiver_count == record_count) {
                auto* record = entry.records.data();
                for (auto const& item : receivers) {
                    changes |= update_shadow_cache_record(record, &item);
                    ++record;
                }
                if (changes == SpotShadowChange{}) {
                    count_updates = false;
                }
            } else {
                entry.records.resize(receiver_count);
                changes |= SpotShadowChange::records_changed;
                copy_shadow_receivers(entry, *light);
            }
        }
        if (count_updates) {
            updates += increment;
        }
        auto fade = 1.0f;
        if (!has_flag(view_state->flags, ViewStateFlag::orthographic)) {
            fade = light_distance_fade(light->radius, light_luminance(*light), candidates[index].distance_squared, 5.0f, 6.0f);
        }
        light->fade = fade;
        auto const changed = changes != SpotShadowChange{};
        manager.prepare_spot_shadow(context, index, view_state, light, changed);
        if (!changed) {
            continue;
        }
        entry.dirty = false;
        entry.age = -entry.update_frequency;
        view_state->pass_type = ViewPassType::shadow;
        auto const layers = view_state->render_layer_mask;
        view_state->render_layer_mask = static_cast<std::uint32_t>(renderer_listener()->filter_message(layers));
        ++mutable_render_view_counter();
        view_state->store_level_of_detail();
        auto const saved_pass_key = current_pass_key;
        current_pass_key = view_state->pass_key;
        view->begin_render(&view_state->viewport);
        render_target_attachment_bits &= ~RenderTargetAttachmentBit::sun_shadows;
        RenderLayerFilter::instance().set(&ALL_LAYERS, false);
        disable_fog();
        render_view_scene(context, view_state, true);
        renderer_listener()->on_scene_event(context, view_state);
        view->end_render();
        current_pass_key = saved_pass_key;
        view_state->render_layer_mask = layers;
    }
    manager.end_spot_shadow_passes(context, view_state, false);
}
}
