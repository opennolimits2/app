#include "nolimits/main_reset_control.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/ride_control_button.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
void MainResetControl::update(std::uint32_t time, PlayEventList**) {
    button.update(time);
}

void MainResetControl::button_pressed(std::int32_t pressed) {
    if (pressed != 0) {
        return;
    }
    Play::instance()->reset_ride_from_panel(coaster.get(), ride);
    button.flash_pressed();
}

MainResetControl::MainResetControl(NLCoaster* new_coaster, Ride* new_ride)
    : RideControl(RideControlCategory::main), coaster(engine::IntrusivePointer<NLCoaster>::retained(new_coaster)), ride(new_ride) {}

MainResetControl::~MainResetControl() = default;

void MainResetControl::build_window_views(engine::JobState* job, engine::gui::Window* window, std::size_t control_index,
                                            engine::RefObject* event_callback, engine::RefObject* bitmap_loader) {
    button.install(window, job, event_callback, bitmap_loader, control_index, 0, ControlPanelButtonStyle::button1, ControlPanelColor::red, "reset.image");
    button.glow_flash_duration = 0x3e8;
    if (button.view != nullptr) {
        button.view->set_enabled(true);
    }
    button.blinking = true;
}
}
