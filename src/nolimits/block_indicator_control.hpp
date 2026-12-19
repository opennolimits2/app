#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/block_ride_control.hpp"
#include "nolimits/control_panel_layout.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/ride_control_lamp.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct BlockNode;
struct PlayEventList;

struct BlockIndicatorControl : BlockRideControl {
    std::string label;
    engine::IntrusivePointer<engine::gui::View> value_view;
    RideControlLamp lamp;

    BlockIndicatorControl(char const* new_label, BlockNode* new_node);
    ~BlockIndicatorControl() override;
    void build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t unused,
                     std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                     engine::gui::BitmapLoader* bitmap_loader) override;
    void update(std::uint32_t time, PlayEventList** events) override;
};
}
