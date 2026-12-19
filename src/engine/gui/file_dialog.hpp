#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/directory_listing.hpp"
#include "engine/gui/file_dialog_flag.hpp"
#include "engine/gui/file_dialog_list_entry.hpp"
#include "engine/gui/file_filter.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_file_dialog.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct FileDialog : Dialog {
    FileDialog(FileDialogFlag const* flags, char const* title, char const* extension, FilePath const* start_path, FilePath const* initial_file,
               char const* filter, RefObject* loader_object);
    ~FileDialog() override;

    using Dialog::handle_object_event;
    bool handle_object_event(GUIObject* source, ObjectEventData const* data) override;
    bool handle_window_event(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second) override;

    struct FavoriteItem : RefObject {
        FavoriteItem(FilePath const& favorite_path, bool resets_path);
        ~FavoriteItem() override;

        FilePath path;
        DirectoryListing listing;
        bool resets_path_on_selection = false;
    };

    IntrusivePointer<ListView> list;
    IntrusivePointer<ListView> favorite_list;
    IntrusivePointer<TextFieldView> filename_field;
    IntrusivePointer<TextFieldView> path_field;
    IntrusivePointer<ButtonView> up_button;
    IntrusivePointer<ButtonView> ok_button;
    IntrusivePointer<ButtonView> cancel_button;
    IntrusivePointer<ButtonView> new_folder_button;
    IntrusivePointer<ScrollView> scroll_view;
    IntrusivePointer<ComboBoxView> filter_combo_box;
    IntrusivePointer<RefObject> file_icon;
    IntrusivePointer<RefObject> folder_icon;
    IntrusivePointer<RefObject> selected_file_icon;
    IntrusivePointer<RefObject> selected_folder_icon;
    IntrusivePointer<ImageView> preview_view;
    IntrusivePointer<RefObject> preview_loader;
    std::vector<FilePath> chosen_paths;
    std::string default_extension;
    std::vector<FileFilter> file_filters;
    IntrusivePointer<FavoriteItem> current_favorite;
    std::int32_t filter_index = -1;
    std::int32_t depth_below_start = 0;
    FilePath preview_path;
    std::int32_t preview_requested_time = 0;
    bool preview_pending = false;
    FileDialogMode mode = FileDialogMode::open;
    bool allows_multiple = false;
    bool confirms_overwrite = false;
    bool has_preview = false;
    bool restricts_to_start_path = false;
    bool opaque_preview = false;

    void refresh_directory();
    void fill_list();
    void update_selection();
    void accept();
    void select_favorite(std::int32_t index);
    void load_preview();
    void populate_favorites(FilePath const& start_path);
    void load_icons();
    void apply_mode_captions();
    void fill_filename_controls(FilePath const& initial_file);
    bool handle_list_selection(ListView& list_view);
    bool handle_list_activation(std::int32_t index);
    bool handle_pressed_event(GUIObject* source);
    FavoriteItem& current_favorite_item();
    static bool confirm_overwrite(FilePath const* path, bool* asked);

private:
    template <typename Reference>
    static bool is_source(Reference const& reference, GUIObject const* source);
    static IntrusivePointer<FavoriteItem> new_favorite(FilePath const& path, bool resets_path);
    static IntrusivePointer<FileDialogListEntry> new_list_entry(std::string const& path, bool is_directory);
    static void replace_icon(IntrusivePointer<RefObject>& slot, IntrusivePointer<Bitmap> const& image);
    static void add_unique_directory(std::vector<FilePath>& directories, FilePath const& directory);
    static IntrusivePointer<FavoriteItem> create_favorite_item(char const* path, bool resets_path_on_selection);
    static bool parse_file_names(char const* file_names_text, std::vector<std::string>* names);
    void attach_folder_icons(ListItem& item, RefObject* user_object);
    void show_selected_file_names(ListView& list_view);
};
}
