#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/ride_control_button.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct NLCoaster;
struct PlayEventList;

struct MainEStopControl : RideControl {
    engine::IntrusivePointer<NLCoaster> coaster;
    RideControlButton button;

    explicit MainEStopControl(NLCoaster* new_coaster);
    ~MainEStopControl() override;
    void update(std::uint32_t time, PlayEventList** events) override;
    void build_window_views(engine::JobState* job, engine::gui::Window* window, std::size_t control_index, engine::RefObject* event_callback,
                            engine::RefObject* bitmap_loader) override;
    void button_pressed(std::int32_t button) override;
};
}
