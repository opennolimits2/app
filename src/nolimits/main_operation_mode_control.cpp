#include "nolimits/main_operation_mode_control.hpp"

#include "engine/system.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/main.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/ride_control_button.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
void MainOperationModeControl::button_pressed(std::int32_t pressed) {
    auto* const owner = coaster.get();
    if (manual_block_mode_supported) {
        if (pressed == 3) {
            third_button.flash_pressed();
            owner->set_block_mode(BlockMode::full_manual);
            return;
        }
        if (pressed == 2) {
            second_button.flash_pressed();
            owner->set_block_mode(BlockMode::manual);
            return;
        }
    } else {
        if (pressed == 3) {
            auto const time = static_cast<std::uint32_t>(engine::System::milliseconds());
            third_button.press_flashing = true;
            third_button.press_flash_start = time;
            if (third_button.view != nullptr) {
                auto const glowing = third_button.glowing || third_button.glow_flashing || third_button.blink_lit;
                third_button.view->set_integer_value(glowing ? 3 : 1);
            }
            return;
        }
        if (pressed == 2) {
            second_button.flash_pressed();
            owner->set_block_mode(BlockMode::full_manual);
            return;
        }
    }
    if (pressed != 1) {
        return;
    }
    first_button.flash_pressed();
    owner->set_block_mode(BlockMode::automatic);
}

void MainOperationModeControl::value_changed(std::int32_t pressed, double value) {
    if (pressed != 0) {
        return;
    }
    auto const requested = static_cast<std::int32_t>(value);
    if (manual_block_mode_supported) {
        if (static_cast<std::uint32_t>(requested) > 2) {
            return;
        }
        coaster->set_block_mode(static_cast<BlockMode>(static_cast<std::uint8_t>(requested + 1)));
        return;
    }
    if (requested == 0) {
        coaster->set_block_mode(BlockMode::automatic);
        return;
    }
    if (requested != 1) {
        return;
    }
    coaster->set_block_mode(BlockMode::full_manual);
}

MainOperationModeControl::MainOperationModeControl(NLCoaster* new_coaster)
    : RideControl(RideControlCategory::main), coaster(engine::IntrusivePointer<NLCoaster>::retained(new_coaster)), manual_block_mode_supported(new_coaster->supports_manual_block_mode()) {}

MainOperationModeControl::~MainOperationModeControl() = default;

void MainOperationModeControl::build_window_views(engine::JobState* job, engine::gui::Window* window, std::size_t control_index,
                                                    engine::RefObject* event_callback, engine::RefObject* bitmap_loader) {
    bool without_third_mode = false;
    if (coaster != nullptr && coaster->operating_mode == OperatingMode::maintenance_guarded) {
        window->set_view_text("mode0.label", "AUTOMATIC");
        window->set_view_text("mode1.label", "MAINTENANCE");
        window->set_view_visible("mode2.label", false);
        without_third_mode = true;
    } else {
        window->set_view_text("mode0.label", "AUTOMATIC");
        window->set_view_text("mode1.label", "MANUAL BLOCK");
        window->set_view_text("mode2.label", "FULL MANUAL");
    }
    first_button.install(window, job, event_callback, bitmap_loader, control_index, 1, ControlPanelButtonStyle::button1, ControlPanelColor::green, "mode0button.image");
    second_button.install(window, job, event_callback, bitmap_loader, control_index, 2, ControlPanelButtonStyle::button1, ControlPanelColor::blue, "mode1button.image");
    if (without_third_mode) {
        window->set_view_visible("mode2button.image", false);
        return;
    }
    third_button.install(window, job, event_callback, bitmap_loader, control_index, 3, ControlPanelButtonStyle::button1, ControlPanelColor::orange, "mode2button.image");
}
}
