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

struct MainOperationModeControl : RideControl {
    engine::IntrusivePointer<NLCoaster> coaster;
    RideControlButton first_button;
    RideControlButton second_button;
    RideControlButton third_button;
    bool manual_block_mode_supported = false;

    explicit MainOperationModeControl(NLCoaster* new_coaster);
    ~MainOperationModeControl() override;
    void build_window_views(engine::JobState* job, engine::gui::Window* window, std::size_t control_index, engine::RefObject* event_callback,
                            engine::RefObject* bitmap_loader) override;
    void update(std::uint32_t time, PlayEventList** events) override;
    void button_pressed(std::int32_t button) override;
    void value_changed(std::int32_t button, double value) override;
};
}
