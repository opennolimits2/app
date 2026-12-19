#include "nolimits/editor_views.hpp"

#include "engine/gui/button_view.hpp"
#include "engine/gui/check_box_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/text_field_view.hpp"
#include "nolimits/edit_view_draw_options.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t INITIATED_BY_GUI = 1;

using engine::gui::GUIObject;
using engine::gui::ObjectEventData;

struct InputBlockGuard {
    InputBlockGuard() {
        enter_input_block();
    }

    ~InputBlockGuard() {
        leave_input_block();
    }
};

}

template <typename Control>
bool Editor::is_source(engine::IntrusivePointer<Control> const& control, GUIObject const* source) {
    return static_cast<GUIObject const*>(control.get()) == source;
}

bool Editor::handle_view_selection(GUIObject* source, ObjectEventData const* data) {
    auto const& edit_views = views->views;
    for (std::size_t position = 0; position < edit_views.size(); ++position) {
        auto* const view = edit_views[position].get();
        auto const index = static_cast<std::int32_t>(position);
        if (is_source(view->view_mode_combo_box, source)) {
            auto mode = view->view_mode;
            mode.mode = static_cast<EditorViewType>(data->argument);
            configure_view(index, INITIATED_BY_GUI, &mode, &view->draw_options, 0);
            return true;
        }
        if (is_source(view->spline_view_mode_combo_box, source)) {
            auto mode = view->view_mode;
            mode.spline_view_mode = static_cast<SplineViewMode>(data->argument);
            configure_view(index, INITIATED_BY_GUI, &mode, &view->draw_options, 1);
            return true;
        }
    }
    return false;
}

bool Editor::handle_view_number(GUIObject* source, ObjectEventData const* data) {
    auto const number = engine::gui::object_event_number(data);
    auto const number_as_float = static_cast<float>(number);
    for (auto const& view : views->views) {
        if (is_source(view->field_of_view_slider, source)) {
            view->set_field_of_view(number_as_float);
            finish_view_change(view.get());
            return true;
        }
        if (is_source(view->snap_distance_field, source)) {
            InputBlockGuard const guard;
            mutable_settings()->snap_distance = unit_system().get()->length_from_unit(number);
            set_other_views_value(view.get(), &EditView::snap_distance_field, number);
            continue;
        }
        if (is_source(view->snap_angle_field, source)) {
            InputBlockGuard const guard;
            mutable_settings()->snap_angle = number_as_float;
            set_other_views_value(view.get(), &EditView::snap_angle_field, number);
        }
    }
    return false;
}

bool Editor::handle_view_pressed(GUIObject* source) {
    for (auto const& view : views->views) {
        if (is_source(view->snap_check_box, source)) {
            view->view_mode.snap = static_cast<engine::gui::View*>(source)->boolean_value();
            return true;
        }
        if (is_source(view->local_check_box, source)) {
            view->set_local(static_cast<engine::gui::View*>(source)->boolean_value(), false);
            finish_view_change(view.get());
            return true;
        }
        if (is_source(view->display_button, source)) {
            show_display_menu(view.get());
            return true;
        }
        if (is_source(view->reset_view_button, source)) {
            view->reset_view();
            return true;
        }
    }
    return false;
}

}
