#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/control_panel_layout.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/ride_control_lamp_button.hpp"
#include "nolimits/train_ride_control.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct NLTrain;
struct PlayEventList;

struct TrainSpeedRideControl : TrainRideControl {
    engine::IntrusivePointer<engine::gui::View> speed_view;
    RideControlLampButton lamp_button;
    std::string label;

    TrainSpeedRideControl(char const* new_label, NLTrain* new_train);
    ~TrainSpeedRideControl() override;
    void update(std::uint32_t time, PlayEventList** events) override;
    void build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t unused,
                     std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                     engine::gui::BitmapLoader* bitmap_loader) override;
    void button_pressed(std::int32_t button) override;
    void value_changed(std::int32_t button, double value) override;
};
}
