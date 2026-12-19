#include "engine/light_render_lists.hpp"

#include "engine/frustum.hpp"
#include "engine/light.hpp"
#include "engine/light_bounding_object.hpp"
#include "engine/view_state.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
namespace {
constexpr std::size_t SPOT_LIGHT_POINTER_STEP = 2;
constexpr std::size_t SPOT_LIGHT_SHADOW_SLOT_STEP = 4;
constexpr std::int32_t UNASSIGNED_SHADOW_SLOT = -1;


bool outside_range(float position, float lower, float upper) {
    return position < lower || position > upper;
}
}

void LightRenderLists::clear() {
    for (auto& list : lists) {
        list.clear();
    }
}

void LightRenderLists::prepare(ViewState const* view_state) {
    for (auto index = static_cast<std::size_t>(LightList::point_inside); index < lists.size(); ++index) {
        lists[index].clear();
    }
    auto const& all_lights = lists[static_cast<std::size_t>(LightList::all_lights)];
    if (all_lights.empty()) {
        return;
    }
    auto const margin = view_state->near * 2.1f;
    auto const& camera = view_state->camera_position;
    for (auto* const light : all_lights) {
        bool unused_result = false;
        if (light->type == LightType::spot) {
            if (!light->bounding_object.intersects_frustum(&view_state->frustum, &unused_result)) {
                continue;
            }
            auto const* const volume = light->bounding_object.has_frustum != 0 ? &light->bounding_object.frustum : nullptr;
            auto const inside = point_inside_frustum(&camera, volume, -margin);
            auto const shadow_slot = light->shadow_slot;
            auto const* const owner = light->cookie_texture.get();
            auto index = static_cast<std::size_t>(inside ? LightList::spot_inside : LightList::spot_outside);
            if (owner != nullptr) {
                index += SPOT_LIGHT_POINTER_STEP;
            }
            if (shadow_slot != UNASSIGNED_SHADOW_SLOT) {
                index += SPOT_LIGHT_SHADOW_SLOT_STEP;
            }
            lists[index].emplace_back(light);
            continue;
        }
        if (light->type != LightType::point) {
            continue;
        }
        if (!light->bounding_object.intersects_frustum(&view_state->frustum, &unused_result)) {
            continue;
        }
        auto const range = margin + light->radius;
        auto const& center = light->direction;
        auto const outside = outside_range(camera.x, center.x - range, center.x + range) || outside_range(camera.y, center.y - range, range + center.y) ||
                             outside_range(camera.z, center.z - range, range + center.z);
        lists[static_cast<std::size_t>(outside ? LightList::point_outside : LightList::point_inside)].emplace_back(light);
    }
}
}
