#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/control_panel_button_view.hpp"
#include "nolimits/control_panel_layout.hpp"
#include "nolimits/control_panel_view.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>

namespace engine {
struct JobState;
}

namespace nolimits {
struct BlockNode;
struct NLCoaster;
struct SwitchableDevice;
struct Ride;
struct NLSpecialTrack;
struct NLTrain;
struct BwdOffFwdSwitchableDevice;
struct PlayEventList;
struct StationStateMachine;

void sanitize_ride_control_label(std::string& label);
void replace_control_view(engine::gui::Window* window, char const* identifier, engine::RefObject* const* view);

struct ControlPanelButtonView;

enum class RideControlCategory {
    main,
    station,
    train,
    block,
    device,
    special_track,
};

struct RideControl {
    RideControlCategory category = RideControlCategory::main;
    bool active = false;

    explicit RideControl(RideControlCategory new_category) : category(new_category) {}
    virtual ~RideControl() = default;

    virtual void build_window_views(engine::JobState* job, engine::gui::Window* window, std::size_t control_index, engine::RefObject* event_callback,
                                    engine::RefObject* bitmap_loader);
    virtual void build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t unused,
                             std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                             engine::gui::BitmapLoader* bitmap_loader);
    virtual void update(std::uint32_t time, PlayEventList** events);
    virtual void button_pressed(std::int32_t button);
    virtual void value_changed(std::int32_t button, double value);
    virtual bool control_enabled(std::string* reason);
};
}
