#include "nolimits/main_e_stop_control.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/ride_control_button.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
void MainEStopControl::update(std::uint32_t time, PlayEventList**) {
    char const* reason = nullptr;
    auto stopped = false;
    auto releasable = false;
    if (auto const* current = coaster.get(); current != nullptr) {
        stopped = current->emergency_stop;
        releasable = current->can_release_emergency_stop(&reason);
    }
    button.set_lit(stopped);
    button.set_blinking(releasable && !stopped);
    button.enable(releasable, reason);
    button.update(time);
}

void MainEStopControl::button_pressed(std::int32_t pressed) {
    if (pressed != 0) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    coaster->set_emergency_stop(!coaster->emergency_stop);
}

MainEStopControl::MainEStopControl(NLCoaster* new_coaster) : RideControl(RideControlCategory::main), coaster(engine::IntrusivePointer<NLCoaster>::retained(new_coaster)) {}

MainEStopControl::~MainEStopControl() = default;

void MainEStopControl::build_window_views(engine::JobState* job, engine::gui::Window* window, std::size_t control_index,
                                            engine::RefObject* event_callback, engine::RefObject* bitmap_loader) {
    button.install(window, job, event_callback, bitmap_loader, control_index, 0, ControlPanelButtonStyle::button2, ControlPanelColor::red, "estop.image");
}
}
