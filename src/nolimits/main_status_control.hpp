#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/ride_control.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct NLCoaster;
struct PlayEventList;

struct MainStatusControl : RideControl {
    engine::IntrusivePointer<NLCoaster> coaster;
    engine::IntrusivePointer<engine::gui::View> status_label;

    explicit MainStatusControl(NLCoaster* new_coaster);
    ~MainStatusControl() override;
    void update(std::uint32_t time, PlayEventList** events) override;
    void build_window_views(engine::JobState* job, engine::gui::Window* window, std::size_t control_index, engine::RefObject* event_callback,
                            engine::RefObject* bitmap_loader) override;
};
}
