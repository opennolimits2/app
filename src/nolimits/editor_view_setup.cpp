#include "nolimits/editor_views.hpp"

#include "engine/allege.hpp"
#include "engine/gui/check_box_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {

namespace {

constexpr std::uint32_t MAXIMUM_EDITOR_VIEWS = 4;

}

void Editor::configure_view(std::int32_t index, std::int32_t initiated_by_gui, EditorViewMode const* mode, EditViewDrawOptions const* draw_options,
                              std::int32_t refresh_everything) {
    ASSERT(static_cast<std::uint32_t>(index) < MAXIMUM_EDITOR_VIEWS);
    auto* const view = obtain_views()->views[static_cast<std::size_t>(index)].get();
    auto const grid = mode->grid;
    auto const snap = mode->snap;
    auto const local = mode->local;
    auto const spline_view_mode = mode->spline_view_mode;
    auto const slot = mode->mode <= EditorViewType::track ? mode->mode : EditorViewType::top;
    auto const perspective_slot = slot >= EditorViewType::perspective;
    view->reset_view_button->set_visible(!perspective_slot);
    view->field_of_view_label->set_visible(perspective_slot);
    view->field_of_view_slider->set_visible(perspective_slot);
    auto* const chosen = view->common_view(slot);
    if (view->active_view != chosen) {
        view->active_view = chosen;
        if ((initiated_by_gui & 1) == 0) {
            view->view_mode_combo_box->select_item(static_cast<std::int32_t>(slot), true);
        }
        view->active_view->set_field_of_view(view->field_of_view);
        view->refresh_layout();
    }
    view->view_mode.mode = slot;
    if (perspective_slot) {
        view->field_of_view_slider->set_numeric_value(static_cast<double>(view->field_of_view));
    }
    view->view_mode.spline_view_mode = spline_view_mode;
    if ((initiated_by_gui & 1) == 0) {
        view->spline_view_mode_combo_box->select_item(static_cast<std::int32_t>(spline_view_mode), true);
    }
    auto const previous_mask = view->shortcut_mask;
    view->draw_options = *draw_options;
    view->view_mode.grid = grid;
    view->view_mode.snap = snap;
    view->snap_check_box->set_boolean_value(snap);
    view->update_layer_mask();
    hide_unshown_layers(view, previous_mask);
    view->variant_mask = 0;
    view->set_local(local, true);
    if (refresh_everything != 0) {
        refresh_view_pending = true;
        refresh_second_pending = true;
        refresh_first_pending = true;
        refresh_third_pending = true;
    }
    view->invalidate_content();
    redraw_pending = 1;
    if (initiated_by_gui != 0 && hover_view != view) {
        hover_view = view;
        refresh_menu_pending = true;
    }
    refresh_panels();
}

void Editor::hide_unshown_layers(EditView* view, std::uint32_t previous_mask) {
    auto hidden = previous_mask & ~view->shortcut_mask;
    for (auto const& other : views->views) {
        if (other.get() != view && other->enabled) {
            hidden &= ~other->shortcut_mask;
        }
    }
    if (hidden != 0 && park != nullptr) {
        park->apply_edit_view_mask(&hidden);
    }
}

}
