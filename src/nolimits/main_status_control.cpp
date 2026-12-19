#include "nolimits/main_status_control.hpp"

#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/text_field_view.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/ride_control.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
void MainStatusControl::update(std::uint32_t, PlayEventList**) {
    auto* label = status_label.get();
    if (label == nullptr) {
        return;
    }
    auto const* current = coaster.get();
    if (!current->running) {
        label->set_foreground_color(0xff00ffff);
        label->set_string_value_checked("NOT RUNNING, NEEDS RESET");
        return;
    }
    if (current->emergency_stop) {
        label->set_foreground_color(0xff0000ff);
        label->set_string_value_checked("EMERGENCY STOP");
        return;
    }
    auto const paused = current->paused;
    label->set_foreground_color(paused ? 0xff00ffffu : 0xff00ff00u);
    label->set_string_value_checked(paused ? "PAUSE ACTIVATED" : "RUNNING");
}

MainStatusControl::MainStatusControl(NLCoaster* new_coaster) : RideControl(RideControlCategory::main), coaster(engine::IntrusivePointer<NLCoaster>::retained(new_coaster)) {}

MainStatusControl::~MainStatusControl() = default;

void MainStatusControl::build_window_views(engine::JobState*, engine::gui::Window* window, std::size_t, engine::RefObject*, engine::RefObject*) {
    auto field = window->find_text_field_view("status.textfield");
    status_label.reset(field.release_ownership());
    if (status_label != nullptr) {
        status_label->set_background_color(0xff000000);
    }
}
}
