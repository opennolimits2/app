#include "engine/gui/gui_file_dialog.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/file_dialog.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/text_field_view.hpp"

#include <string>
#include <vector>

namespace engine::gui {

namespace {

bool handle_ok_pressed(FileDialog& dialog) {
    if (dialog.mode == FileDialogMode::select_folder || dialog.chosen_paths.size() != 1) {
        dialog.accept();
        return true;
    }
    auto const& chosen = dialog.chosen_paths.front();
    if (!File::path_exists(chosen) || !File::path_is_directory(chosen)) {
        dialog.accept();
        return true;
    }
    dialog.current_favorite_item().listing.set_path(chosen);
    dialog.refresh_directory();
    return true;
}

bool handle_up_pressed(FileDialog& dialog) {
    if (!dialog.current_favorite_item().listing.go_up()) {
        return true;
    }
    if (dialog.restricts_to_start_path) {
        --dialog.depth_below_start;
    }
    dialog.refresh_directory();
    return true;
}

bool handle_new_folder_pressed(FileDialog& dialog) {
    FilePath created;
    if (dialog.current_favorite_item().listing.create_folder(created)) {
        if (dialog.mode == FileDialogMode::select_folder) {
            dialog.current_favorite_item().listing.set_path(created);
        }
        dialog.refresh_directory();
    }
    return true;
}

}

template <typename Reference>
bool FileDialog::is_source(Reference const& reference, GUIObject const* source) {
    return reference.get() == source;
}

bool FileDialog::handle_pressed_event(GUIObject* source) {
    if (source->has_identifier("gui.ok")) {
        return handle_ok_pressed(*this);
    }
    if (source->has_identifier("gui.cancel")) {
        request_close(DialogResult::cancelled);
        return true;
    }
    if (is_source(up_button, source)) {
        return handle_up_pressed(*this);
    }
    if (is_source(new_folder_button, source)) {
        return handle_new_folder_pressed(*this);
    }
    return false;
}

bool FileDialog::handle_object_event(GUIObject* source, ObjectEventData const* data) {
    switch (static_cast<ViewEvent>(data->type)) {
    case ViewEvent::pressed:
        return handle_pressed_event(source);
    case ViewEvent::string_value_changed:
        if (!is_source(filename_field, source)) {
            return false;
        }
        update_selection();
        return true;
    case ViewEvent::selection_changed:
        if (is_source(list, source)) {
            return handle_list_selection(*list.get());
        }
        if (is_source(favorite_list, source)) {
            select_favorite(favorite_list->selected_index());
            return true;
        }
        return false;
    case ViewEvent::item_double_clicked:
        if (is_source(list, source)) {
            return handle_list_activation(data->argument);
        }
        if (is_source(favorite_list, source)) {
            select_favorite(data->argument);
            return true;
        }
        return false;
    case ViewEvent::combo_selection_changed:
        if (filter_combo_box.get() != nullptr && is_source(filter_combo_box, source) && filter_index != filter_combo_box->selected_index) {
            fill_list();
        }
        return false;
    default:
        return false;
    }
}

}
