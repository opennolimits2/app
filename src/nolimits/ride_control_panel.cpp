#include "nolimits/ride_control_panel.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event_callback.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_map_view.hpp"
#include "engine/gui/label_view.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/control_panel13_state_switch_view.hpp"
#include "nolimits/control_panel_knob_view.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/ride_control.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

namespace nolimits {

namespace {

constexpr std::uint32_t LABEL_FOREGROUND = 0xff000000;

bool change_transparency(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const window = source->containing_window();
    if (window == nullptr) {
        return true;
    }
    auto* const knob = dynamic_cast<ControlPanel13StateSwitchView*>(source);
    if (knob == nullptr) {
        return true;
    }
    double const maximum = !head_mounted_mode() ? 0.3f : 0.2f;
    auto const value = static_cast<float>(knob->value_for_position(data->argument, 1.0, maximum));
    auto const limited = std::fmin(value, 1.0f);
    window->fade = value > 0.0f ? limited : 0.0f;
    return true;
}

}

void LabelForegroundAssigner::visit(engine::gui::View* view) {
    auto* const label = view->as_label_view();
    if (label == nullptr) {
        return;
    }
    label->set_foreground_color(LABEL_FOREGROUND);
}

bool ride_control_event(Ride* ride_argument, engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const ride = Play::instance() != nullptr ? ride_argument : nullptr;
    std::int32_t button = 0;
    switch (static_cast<engine::gui::ViewEvent>(data->type)) {
    case engine::gui::ViewEvent::integer_value_changed: {
        if (source->has_identifier("transparency.knob")) {
            return change_transparency(source, data);
        }
        if (ride == nullptr) {
            return false;
        }
        auto* const control = ride->find_active_control(source, button);
        if (control == nullptr) {
            return false;
        }
        control->value_changed(button, static_cast<double>(data->argument));
        return true;
    }
    case engine::gui::ViewEvent::boolean_value_changed: {
        if (ride == nullptr) {
            return false;
        }
        auto* const control = ride->find_active_control(source, button);
        if (control == nullptr) {
            return false;
        }
        control->value_changed(button, data->argument != 0 ? 1.0 : 0.0);
        return true;
    }
    case engine::gui::ViewEvent::pressed: {
        if (ride == nullptr) {
            return false;
        }
        auto* const control = ride->find_active_control(source, button);
        if (control == nullptr) {
            return false;
        }
        control->button_pressed(button);
        return true;
    }
    default:
        return false;
    }
}

void build_ride_control_panel(engine::JobState* job, Ride* ride, engine::gui::Window* window, engine::RefObject* bitmap_loader) {
    auto* const loader = static_cast<engine::gui::BitmapLoader*>(bitmap_loader);
    std::string title;
    if (ride != nullptr) {
        std::string coaster_name;
        auto const* const coaster = ride->coaster.get();
        if (coaster != nullptr && !coaster->name().empty()) {
            coaster_name = coaster->name();
        }
        if (coaster_name.empty()) {
            coaster_name.assign("Unnamed Ride");
        }
        title = std::move(coaster_name);
        if (!title.empty()) {
            title.append(" Control Panel");
        }
    }
    if (title.empty()) {
        title.assign("Ride Control Panel");
    }
    auto label = window->find_label_view("ride.label");
    if (label.get() != nullptr) {
        sanitize_ride_control_label(title);
        label->set_text(title.c_str());
    }
    window->set_title(title);
    engine::IntrusivePointer<engine::gui::View> view;
    if (ride != nullptr && ride->coaster != nullptr && ride->coaster->operating_mode == OperatingMode::maintenance_guarded) {
        view = window->find_view("blocks.view");
        if (view.get() != nullptr) {
            view->set_text("States");
        }
    }
    engine::IntrusivePointer<engine::RefObject> callback_reference(new engine::gui::ObjectEventCallbackStaticImpl<Ride*>(&ride_control_event, ride));
    auto knob = window->find_image_map_view("transparency.knob");
    if (knob.get() != nullptr) {
        auto* const typed = dynamic_cast<ControlPanelKnobView*>(knob.get());
        if (typed != nullptr) {
            auto const position = typed->position_for_value(static_cast<double>(window->fade), 1.0, 0.3f);
            typed->set_integer_value(position);
            typed->set_event_callback(callback_reference);
        }
    }
    if (ride != nullptr) {
        auto const count = static_cast<std::uint32_t>(ride->controls.size());
        if (static_cast<std::int32_t>(count) >= 1) {
            for (std::uint64_t position = 0; position != count; ++position) {
                ASSERT_VECTOR_INDEX(position, ride->controls.size());

                auto* const control = ride->controls[position].get();
                if (control->category != RideControlCategory::main) {
                    continue;
                }
                control->build_window_views(job, window, position, callback_reference.get(), bitmap_loader);
                control->active = true;
            }
        }
        view = window->find_view("stations.view");
        if (view.get() != nullptr) {
            ride->build_station_controls(job, callback_reference.get(), view.get(), loader);
        }
        view = window->find_view("trains.view");
        if (view.get() != nullptr) {
            ride->build_train_controls(job, callback_reference.get(), view.get(), loader);
        }
        view = window->find_view("switches.view");
        if (view.get() != nullptr) {
            ride->build_special_track_controls(job, callback_reference.get(), view.get(), loader);
        }
        view = window->find_view("devices.view");
        if (view.get() != nullptr) {
            ride->build_device_controls(job, callback_reference.get(), view.get(), loader);
        }
        view = window->find_view("blocks.view");
        if (view.get() != nullptr) {
            ride->build_block_controls(job, callback_reference.get(), view.get(), loader);
        }
    } else {
        window->set_view_string("onoffkey.image", "base:data/coaster/controlpanel/rendered/key_out_state2.png");
        window->set_view_text("mode0.label", "");
        window->set_view_text("mode1.label", "");
        window->set_view_text("mode2.label", "");
    }
    LabelForegroundAssigner assigner;
    window->content_view_object()->iterate(&assigner);
    callback_reference.reset();
    label.reset();
    knob.reset();
    view.reset();
}

}
