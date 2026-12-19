#include "nolimits/main_menu_pointer_state.hpp"

#include "engine/stereo_view_setup.hpp"
#include "nolimits/main_menu_holder.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <array>

namespace nolimits {
void MainMenuPointerState::update(engine::StereoViewSetup const* setup, MainMenuContent* content) {
    auto const first_active = content->first_layer.input_active;
    auto const second_active = content->second_layer.input_active;
    gestures.extra_button_bits = setup->head_mounted_frame;
    MainMenuLayer* layer = nullptr;
    if (first_active) {
        if (gestures.active_hand == ActiveHand::first || !second_active) {
            gestures.active_hand = ActiveHand::first;
            layer = &content->first_layer;
        } else if (gestures.active_hand == ActiveHand::none || gestures.active_hand == ActiveHand::second) {
            layer = &content->second_layer;
            gestures.active_hand = ActiveHand::second;
        }
    } else if (second_active) {
        layer = &content->second_layer;
        gestures.active_hand = ActiveHand::second;
    }
    auto const first_expected = gestures.active_hand == ActiveHand::first;
    if (content->first_layer.selected != first_expected) {
        content->first_layer.selected = first_expected;
        content->first_layer.color_pending = false;
        content->first_layer.apply_hand_color();
    }
    auto const second_expected = gestures.active_hand == ActiveHand::second;
    if (content->second_layer.selected != second_expected) {
        content->second_layer.selected = second_expected;
        content->second_layer.color_pending = false;
        content->second_layer.apply_hand_color();
    }
    if (layer == nullptr) {
        mouse.tracking = 0;
        engine::gui::set_mouse_state(&mouse);
        return;
    }
    mouse.tracking = 1;
    mouse.position = layer->hand_position;
    mouse.direction = layer->pointer_direction;
    mouse.buttons_down[0] = layer->first_button;
    mouse.buttons_down[1] = layer->second_button;
    mouse.buttons_down[2] = layer->trigger > 0.5f;
    mouse.stick = layer->stick;
    engine::gui::set_mouse_state(&mouse);
}
}
