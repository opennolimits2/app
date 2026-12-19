#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/log_function.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/editor.hpp"

#include "nolimits/main_application.hpp"
#include "nolimits/version.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {

bool Editor::confirm_view_display(EditView* view, EditViewLayer required, bool needs_spline) {
    auto const shows_spline = needs_spline && view->view_mode.spline_view_mode == SplineViewMode::none;
    auto const missing = required & ~static_cast<EditViewLayer>(view->shortcut_mask);
    if (missing == EditViewLayer::none && !shows_spline) {
        return true;
    }
    struct DisplayOption {
        EditViewLayer layer;
        char const* name;
        bool* shown;
    };
    auto options = view->draw_options;
    std::array const display_options = {
        DisplayOption{.layer = EditViewLayer::vertices, .name = "vertices", .shown = &options.vertices},
        DisplayOption{.layer = EditViewLayer::scenery, .name = "scenery", .shown = &options.scenery},
        DisplayOption{.layer = EditViewLayer::roll_points, .name = "Roll Points", .shown = &options.roll_points},
        DisplayOption{.layer = EditViewLayer::supports, .name = "supports", .shown = &options.supports},
        DisplayOption{.layer = EditViewLayer::support_nodes, .name = "supports nodes", .shown = &options.support_nodes},
        DisplayOption{.layer = EditViewLayer::separators, .name = "Separators", .shown = &options.separators},
        DisplayOption{.layer = EditViewLayer::additional_points, .name = "additional points", .shown = &options.additional},
        DisplayOption{.layer = EditViewLayer::paths, .name = "paths", .shown = &options.spaths},
        DisplayOption{.layer = EditViewLayer::track, .name = "track", .shown = &options.wireframe_track},
    };
    std::string names;
    auto const add_name = [&names](char const* name) {
        if (!names.empty()) {
            names += " and ";
        }
        names += name;
    };
    for (auto const& option : display_options) {
        if (has_flag(missing, option.layer)) {
            add_name(option.name);
            *option.shown = true;
        }
    }
    if (shows_spline) {
        add_name("the spline");
    }
    if (names.empty()) {
        engine::log_error("Internal error: Unknown display bits: %llu\n", static_cast<unsigned long long>(required));
        return true;
    }
    auto const text = "The display of " + names + " is disabled for this view.\nPress OK to enable it.";
    auto const buttons = engine::gui::MessageDialogFlag::ok_cancel | engine::gui::MessageDialogFlag::info_icon;
    if (engine::gui::MessageDialog::show_modal(application_name, text.c_str(), &buttons) != engine::gui::DialogResult::accepted) {
        return false;
    }
    view->draw_options = options;
    if (shows_spline) {
        view->view_mode.spline_view_mode = SplineViewMode::spline;
        view->spline_view_mode_combo_box->select_item(static_cast<std::int32_t>(SplineViewMode::spline), true);
    }
    view->update_layer_mask();
    view->invalidate_content();
    refresh_menu_pending = true;
    refresh_panels();
    return false;
}

}
