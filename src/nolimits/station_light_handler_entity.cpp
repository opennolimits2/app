#include "nolimits/station_light_handler_entity.hpp"

#include "engine/engine.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/park.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_control.hpp"

#include <algorithm>

namespace nolimits {
StationLightHandlerEntity::StationLightHandlerEntity(CoasterIntern* owner, void*, SceneObjectInstance* scene_instance, bool blinking) {
    owner_intern = owner;
    instance = engine::IntrusivePointer<SceneObjectInstance>::retained(scene_instance);
    reset_pending = false;
    blinks = blinking;
    brightness = 0;
    random_phase = static_cast<float>(engine::random_fraction() * 0x1.4cccccp0);
    blink_timer = 0;
    light_color = {};
    on_element = scene_instance->element_index("on");
    off_element = scene_instance->element_index("off");
    light_index = scene_instance->find_light("the_light");
    scene_instance->light_color(light_index, &light_color, false);
    if (blinking) {
        scene_instance->set_elements_visible(false);
    }
    auto* const held = instance.get();
    blink_timer = 0;
    brightness = 0;
    set_scene_object_element_visible(held, on_element, false);
    set_scene_object_element_visible(held, off_element, true);
    held->set_light_enabled(light_index, false);
    engine::register_tick_entity(this, false);
}

StationLightHandlerEntity::~StationLightHandlerEntity() {
    engine::unregister_tick_entity(this);
}

void StationLightHandlerEntity::update(float elapsed, bool lights_on) {
    auto* const held = instance.get();
    if (elapsed < 0.0f) {
        blink_timer = 0;
        brightness = static_cast<float>(lights_on);
        set_scene_object_element_visible(held, on_element, lights_on);
        set_scene_object_element_visible(held, off_element, !lights_on);
        held->set_light_enabled(light_index, lights_on);
        return;
    }
    float level = brightness;
    if (lights_on) {
        if (level == 1.0f) {
            return;
        }
        if (!(blink_timer >= random_phase)) {
            blink_timer = blink_timer + elapsed;
            return;
        }
        if (level == 0.0f) {
            held->set_light_enabled(light_index, true);
            if (!blinks) {
                set_scene_object_element_visible(held, on_element, true);
                set_scene_object_element_visible(held, off_element, false);
            }
        }
        level = std::min(elapsed * 0.1f + brightness, 1.0f);
        brightness = level;
    } else {
        if (level == 0.0f) {
            return;
        }
        level = level - elapsed;
        brightness = level;
        if (level <= 0.0f) {
            held->set_light_enabled(light_index, false);
            if (!blinks) {
                set_scene_object_element_visible(held, on_element, false);
                set_scene_object_element_visible(held, off_element, true);
            }
            brightness = 0;
            blink_timer = 0;
            return;
        }
    }
    engine::Vector3<float> const color = {.x = light_color.x * level, .y = light_color.y * level, .z = level * light_color.z};
    held->set_light_color(light_index, &color, false);
}

void StationLightHandlerEntity::play_begin() {
    auto* const held = instance.get();
    blink_timer = 0;
    brightness = 0;
    set_scene_object_element_visible(held, on_element, false);
    set_scene_object_element_visible(held, off_element, true);
    held->set_light_enabled(light_index, false);
    reset_pending = true;
}

void StationLightHandlerEntity::tick(engine::TickEntityData const* data) {
    if (data->paused || !data->last_step) {
        return;
    }
    auto* const park = owner_intern->owner_coaster->park;
    auto lights_on = false;
    if (park != nullptr) {
        lights_on = park->sun_elevation() < 0.27f;
    }
    auto const elapsed = !reset_pending ? data->frame_time : -1.0f;
    update(elapsed, lights_on);
    reset_pending = false;
}

void StationLightHandlerEntity::play_end() {
    auto* const held = instance.get();
    blink_timer = 0;
    brightness = 0;
    set_scene_object_element_visible(held, on_element, false);
    set_scene_object_element_visible(held, off_element, true);
    held->set_light_enabled(light_index, false);
}
}
