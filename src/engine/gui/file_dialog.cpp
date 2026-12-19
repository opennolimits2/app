#include "engine/gui/file_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/application_callback_handler.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/border_view.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/direct_image_proxy.hpp"
#include "engine/gui/file_dialog_list_entry.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_file_dialog.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_recent_data.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/preview_information.hpp"
#include "engine/gui/preview_loader.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/job_state.hpp"
#include "engine/renderer.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
namespace {
constexpr auto window_style = WindowStyle::titled | WindowStyle::resizable | WindowStyle::movable | WindowStyle::centered | WindowStyle::modal |
                            WindowStyle::closable;

constexpr std::int32_t MAXIMUM_RECENT_FOLDERS = 10;

struct FavoriteDirectory {
    SpecialDirectory type;
    char const* label;
};

constexpr std::array FAVORITE_DIRECTORIES = {
    FavoriteDirectory{.type = SpecialDirectory::documents, .label = "Documents"},
    FavoriteDirectory{.type = SpecialDirectory::desktop, .label = "Desktop"},
    FavoriteDirectory{.type = SpecialDirectory::downloads, .label = "Downloads"},
};

FileDialogListEntry* as_list_entry(RefObject* object) {
    return dynamic_cast<FileDialogListEntry*>(object);
}

FileDialog::FavoriteItem* as_favorite_item(RefObject* object) {
    return dynamic_cast<FileDialog::FavoriteItem*>(object);
}

bool contains_path(std::vector<FilePath> const& paths, FilePath const& candidate) {
    return std::any_of(paths.begin(), paths.end(), [&](FilePath const& path) { return path.text == candidate.text; });
}

template <typename Visitor>
void for_each_selected_file(ListView& list_view, Visitor&& visit) {
    auto const count = static_cast<std::int32_t>(list_view.items.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const item = list_view.item(index);
        if (item->selected == 0 || item->user_object == nullptr) {
            continue;
        }
        auto* const entry = as_list_entry(item->user_object.get());
        if (entry != nullptr && !entry->is_directory) {
            visit(*entry);
        }
    }
}
}

FileDialog::FavoriteItem& FileDialog::current_favorite_item() {
    ASSERT(current_favorite.get() != nullptr);
    return *current_favorite.get();
}

IntrusivePointer<FileDialog::FavoriteItem> FileDialog::new_favorite(FilePath const& path, bool resets_path) {
    return IntrusivePointer<FileDialog::FavoriteItem>{new FileDialog::FavoriteItem(path, resets_path)};
}

IntrusivePointer<FileDialogListEntry> FileDialog::new_list_entry(std::string const& path, bool is_directory) {
    return IntrusivePointer<FileDialogListEntry>{new FileDialogListEntry(path, is_directory)};
}

void FileDialog::replace_icon(IntrusivePointer<RefObject>& slot, IntrusivePointer<Bitmap> const& image) {
    if (image.get() == nullptr) {
        return;
    }
    slot = IntrusivePointer<RefObject>{new DirectImageProxy(image.get())};
}

void FileDialog::attach_folder_icons(ListItem& item, RefObject* user_object) {
    item.set_image(folder_icon.get(), true);
    item.set_selected_image(selected_folder_icon.get(), true);
    item.set_user_object(user_object);
}

void FileDialog::add_unique_directory(std::vector<FilePath>& directories, FilePath const& directory) {
    if (File::path_exists(directory) && File::path_is_directory(directory) && !contains_path(directories, directory)) {
        directories.push_back(directory);
    }
}

void FileDialog::show_selected_file_names(ListView& list_view) {
    auto selected_files = std::int32_t{0};
    for_each_selected_file(list_view, [&](FileDialogListEntry const&) { ++selected_files; });
    if (selected_files == 1) {
        for_each_selected_file(list_view, [&](FileDialogListEntry const& entry) {
            std::string name;
            entry.path.get_file_name(name);
            if (filename_field.get() != nullptr) {
                filename_field->set_string_value_checked(name.c_str());
            }
        });
        return;
    }
    if (selected_files < 2) {
        return;
    }
    std::string names;
    auto remaining = selected_files;
    for_each_selected_file(list_view, [&](FileDialogListEntry const& entry) {
        std::string name;
        entry.path.get_file_name(name);
        names.push_back('"');
        names.append(name);
        names.push_back('"');
        if (remaining >= 2) {
            names.push_back(' ');
        }
        --remaining;
    });
    if (filename_field.get() != nullptr) {
        filename_field->set_string_value_checked(names.c_str());
    }
}

void FileDialog::populate_favorites(FilePath const& start_path) {
    auto* const favorites = favorite_list.get();
    for (auto const& [type, label] : FAVORITE_DIRECTORIES) {
        FilePath directory;
        System::get_special_directory(type, directory, nullptr);
        if (directory.text.empty()) {
            continue;
        }
        auto favorite = new_favorite(directory, true);
        auto* const item = favorites->add_text_item(label, false);
        attach_folder_icons(*item, favorite.get());
    }
    VolumeEntry volume;
    for (volume.index = 0; renderer_listener()->on_message(RendererMessage::base_directory_query, &volume) != 0; ++volume.index) {
        if (volume.path.text.empty()) {
            continue;
        }
        auto favorite = new_favorite(volume.path, true);
        auto* const item = favorites->add_text_item(volume.name.c_str(), false);
        attach_folder_icons(*item, favorite.get());
    }
    favorites->add_separator(false);
    auto added_volume = false;
    {
        DirectoryListing root_listing;
        root_listing.set_path_or_current_directory(FilePath("/"));
        root_listing.list();
        auto const count = root_listing.directory_count();
        for (std::size_t index = 0; index != count; ++index) {
            auto* const found = root_listing.directory_at(index);
            if (found->type != FileFindType::volume) {
                continue;
            }
            FilePath found_path;
            found_path.text = found->path;
            auto favorite = new_favorite(found_path, true);
            auto* const item = favorites->add_text_item(found->label().c_str(), false);
            attach_folder_icons(*item, favorite.get());
            added_volume = true;
        }
    }
    if (added_volume) {
        favorites->add_separator(false);
    }
    auto file_system = create_favorite_item("/", false);
    file_system->listing.set_path_or_current_directory(start_path);
    auto* const item = favorites->add_text_item("File System", false);
    attach_folder_icons(*item, file_system.get());
    if (current_favorite.get() != file_system.get()) {
        current_favorite = IntrusivePointer<FileDialog::FavoriteItem>::retained(file_system.get());
    }
    auto const file_system_index = static_cast<std::int32_t>(favorites->items.size()) - 1;
    file_system.reset();
    std::vector<FilePath> recent_folders;
    auto& recent = recent_data();
    for (auto const& folder : recent.folders) {
        if (!folder.text.empty()) {
            add_unique_directory(recent_folders, folder);
        }
    }
    FilePath containing_directory;
    for (auto const& file : recent.files) {
        if (!File::path_exists(file) || File::path_is_directory(file)) {
            continue;
        }
        containing_directory = file;
        containing_directory.reduce_to_directory();
        add_unique_directory(recent_folders, containing_directory);
    }
    if (!recent_folders.empty()) {
        favorites->add_separator(false);
        auto remaining = MAXIMUM_RECENT_FOLDERS;
        for (auto const& folder : recent_folders) {
            auto const name = folder.file_name();
            auto* const recent_item = favorites->add_text_item(name.c_str(), false);
            auto favorite = new_favorite(folder, true);
            favorite->listing.set_path_or_current_directory(folder);
            attach_folder_icons(*recent_item, favorite.get());
            if (--remaining == 0) {
                break;
            }
        }
    }
    favorites->set_selected_index(file_system_index, false);
    favorites->layout();
}

void FileDialog::load_icons() {
    IntrusivePointer<Bitmap> image;
    auto* const current_skin = skin();
    if (current_skin == nullptr) {
        return;
    }
    auto* const skin_class = current_skin->find_class("fileDialog");
    if (skin_class == nullptr) {
        return;
    }
    auto* const style = skin_class->find_style(nullptr);
    if (style == nullptr) {
        return;
    }
    image = style->find_image("selecticonFile");
    replace_icon(selected_file_icon, image);
    image = style->find_image("selecticonFolder");
    replace_icon(selected_folder_icon, image);
    image = style->find_image("iconFile");
    replace_icon(file_icon, image);
    image = style->find_image("iconFolder");
    replace_icon(folder_icon, image);
}

void FileDialog::apply_mode_captions() {
    auto& button = (*ok_button.get());
    if (mode == FileDialogMode::select_folder) {
        button.set_text("Select");
        button.set_disabled_message("No folder selected");
    } else if (mode == FileDialogMode::save) {
        button.set_text("Save");
        button.set_disabled_message("No file selected or selected file cannot be saved");
    } else if (mode == FileDialogMode::open) {
        button.set_text("Open");
        button.set_disabled_message("No file selected or selected file cannot be opened");
    } else {
        button.set_text("OK");
    }
}

void FileDialog::fill_filename_controls(FilePath const& initial_file) {
    filename_field = find_text_field_view("filename.textfield");
    ASSERT(filename_field.get() != nullptr);
    set_default_button_view(filename_field.get());
    if (!initial_file.text.empty()) {
        std::string name;
        initial_file.get_file_name(name);
        filename_field->set_string_value_checked(name.c_str());
    }
    filter_combo_box = find_combo_box_view("filetype.combobox");
    ASSERT(filter_combo_box.get() != nullptr);
    for (auto const& filter : file_filters) {
        filter_combo_box->add_item(filter.description.c_str(), false);
    }
    filter_combo_box->select_item(file_filters.empty() ? -1 : 0, false);
    filter_combo_box->refresh_items();
}

bool FileDialog::handle_list_selection(ListView& list_view) {
    show_selected_file_names(list_view);
    if (mode == FileDialogMode::select_folder) {
        update_selection();
    }
    return true;
}

bool FileDialog::handle_list_activation(std::int32_t index) {
    auto* const item = list->item(index);
    auto* const user_object = item->user_object.get();
    auto const user = IntrusivePointer<RefObject>::retained(user_object);
    if (user.get() == nullptr) {
        return true;
    }
    auto* const entry = as_list_entry(user.get());
    if (entry == nullptr) {
        return true;
    }
    if (!entry->is_directory) {
        if (ok_button.get() != nullptr && ok_button->is_enabled()) {
            accept();
        }
        return true;
    }
    current_favorite_item().listing.set_path(entry->path);
    if (restricts_to_start_path) {
        ++depth_below_start;
    }
    refresh_directory();
    return true;
}

FileDialog::FileDialog(FileDialogFlag const* flags, char const* title, char const* extension, FilePath const* start_path, FilePath const* initial_file,
                       char const* filter, RefObject* loader_object)
    : preview_loader(IntrusivePointer<RefObject>::retained(loader_object)) {
    auto const requested = *flags;
    if (has_flag(requested, FileDialogFlag::select_folder)) {
        mode = FileDialogMode::select_folder;
    } else {
        has_preview = loader_object != nullptr;
        if (has_flag(requested, FileDialogFlag::open)) {
            mode = FileDialogMode::open;
            allows_multiple = has_flag(requested, FileDialogFlag::multiple_selection);
        } else {
            mode = FileDialogMode::save;
            confirms_overwrite = !has_flag(requested, FileDialogFlag::skip_overwrite_confirmation);
        }
    }
    opaque_preview = has_flag(requested, FileDialogFlag::opaque_preview);
    restricts_to_start_path = has_flag(requested, FileDialogFlag::restrict_to_start_path);
    load_icons();
    {
        JobState job;
        engine::FilePath const window_path("base:data/gui/nl3d/filedialog.xml");
        load(job, window_path, true);
    }
    favorite_list = find_list_view("favorite.list");
    ASSERT(favorite_list.get() != nullptr);
    populate_favorites(*start_path);
    if (extension != nullptr) {
        default_extension.assign(extension);
    }
    if (filter != nullptr) {
        FileFilter::parse(filter, file_filters);
    }
    auto style = window_style;
    set_style(&style);
    apply_current_skin();
    set_title_text(title != nullptr ? title : "");
    Point const origin;
    auto const content_width = scaled(600);
    auto const content_height = scaled(400);
    set_content_rect(&origin, content_width, content_height);
    set_fires_update_events(true);
    set_minimum_size(rect.width, rect.height);
    ok_button = find_button_view("gui.ok");
    ASSERT(ok_button.get() != nullptr);
    apply_mode_captions();
    cancel_button = find_button_view("gui.cancel");
    ASSERT(cancel_button.get() != nullptr);
    path_field = find_text_field_view("filepath.textfield");
    ASSERT(path_field.get() != nullptr);
    up_button = find_button_view("up.button");
    ASSERT(up_button.get() != nullptr);
    depth_below_start = 0;
    if (restricts_to_start_path) {
        up_button->set_enabled(false);
    }
    new_folder_button = find_button_view("newfolder.button");
    ASSERT(up_button.get() != nullptr);
    if (has_preview) {
        preview_view = find_image_view("preview.imageview");
        ASSERT(preview_view.get() != nullptr);
        preview_view->set_keep_proportions(true);
        preview_view->set_alpha_blending(!opaque_preview);
    } else {
        set_view_visible("preview.border", false);
    }
    if (mode == FileDialogMode::select_folder) {
        set_view_visible("filename.textfield", false);
        set_view_visible("filename.label", false);
        set_view_visible("filetype.combobox", false);
        set_view_visible("filetype.label", false);
    } else {
        fill_filename_controls(*initial_file);
    }
    list = find_list_view("items.list");
    ASSERT(list.get() != nullptr);
    list->set_selection_mode(allows_multiple ? SelectMode::multiple : SelectMode::single);
    scroll_view = find_scroll_view("items.scrollview");
    ASSERT(scroll_view.get() != nullptr);
    auto const border = find_border_view("main.border");
    ASSERT(border.get() != nullptr);
    if (mode == FileDialogMode::select_folder) {
        auto attachment = border->attachment;
        attachment.bottom_margin = scaled(10);
        border->set_attachment(attachment);
    }
    refresh_directory();
}

FileDialog::~FileDialog() {
    current_favorite.reset();
    preview_loader.reset();
    preview_view.reset();
    selected_folder_icon.reset();
    selected_file_icon.reset();
    folder_icon.reset();
    file_icon.reset();
    filter_combo_box.reset();
    scroll_view.reset();
    new_folder_button.reset();
    cancel_button.reset();
    ok_button.reset();
    up_button.reset();
    path_field.reset();
    filename_field.reset();
    favorite_list.reset();
    list.reset();
}

bool FileDialog::handle_window_event(Window*, WindowEvent type, std::int32_t argument, Variant const*, Variant const*) {
    if (type != WindowEvent::update) {
        return false;
    }
    if (preview_pending && static_cast<std::uint32_t>(argument) - static_cast<std::uint32_t>(preview_requested_time) >= 0x97) {
        preview_pending = false;
        load_preview();
    }
    return true;
}

void FileDialog::refresh_directory() {
    auto& favorite = current_favorite_item();
    auto const read_only = favorite.listing.is_read_only();
    if (up_button.get() != nullptr) {
        auto const confined_to_start = restricts_to_start_path && depth_below_start < 1;
        up_button->set_enabled(!confined_to_start && favorite.listing.can_go_up());
    }
    if (path_field.get() != nullptr) {
        std::string text;
        favorite.listing.path.get_text(text);
        path_field->set_string_value_checked(text.c_str());
    }
    if (new_folder_button.get() != nullptr) {
        new_folder_button->set_enabled(!read_only);
    }
    fill_list();
    update_selection();
}

void FileDialog::fill_list() {
    if (list.get() == nullptr) {
        return;
    }
    list->clear_items(false);
    auto& listing = current_favorite_item().listing;
    listing.list();
    auto const directory_count = listing.directory_count();
    for (std::size_t index = 0; index != directory_count; ++index) {
        auto* const found = listing.directory_at(index);
        if (found->hidden) {
            continue;
        }
        auto entry = new_list_entry(found->path, true);
        auto item = ListItem::create_with_text(&found->label());
        item->set_image(folder_icon.get(), true);
        item->set_selected_image(selected_folder_icon.get(), true);
        item->set_user_object(entry.get());
        list->add_item(std::move(item), false);
    }
    auto const has_no_filters = file_filters.empty();
    filter_index = has_no_filters ? -1 : 0;
    if (filter_combo_box.get() != nullptr) {
        auto const selected = filter_combo_box->selected_index;
        filter_index = has_no_filters || selected != -1 ? selected : 0;
    }
    if (mode != FileDialogMode::select_folder) {
        auto const file_count = listing.file_count();
        for (std::size_t index = 0; index != file_count; ++index) {
            auto* const found = listing.file_at(index);
            if (found->hidden) {
                continue;
            }
            FilePath found_path;
            found_path.text = found->path;
            if (filter_index != -1 && !file_filters[filter_index].matches(found_path)) {
                continue;
            }
            auto entry = new_list_entry(found->path, false);
            auto item = ListItem::create_with_text(&found->label());
            item->set_image(file_icon.get(), true);
            item->set_selected_image(selected_file_icon.get(), true);
            item->set_user_object(entry.get());
            list->add_item(std::move(item), false);
        }
    }
    list->layout();
    Point const origin;
    scroll_view->scroll_to(&origin);
}

void FileDialog::update_selection() {
    chosen_paths.clear();
    if (ok_button.get() != nullptr) {
        auto& listing = current_favorite_item().listing;
        auto& ok = (*ok_button.get());
        switch (mode) {
        case FileDialogMode::select_folder: {
            auto path = listing.path;
            ListItem* item = nullptr;
            if (list.get() != nullptr) {
                auto const selected = list->selected_index();
                if (selected != -1) {
                    item = list->item(selected);
                }
            }
            auto* const user_object = item != nullptr ? item->user_object.get() : nullptr;
            auto* const entry = as_list_entry(user_object);
            if (entry != nullptr) {
                path = entry->path;
                chosen_paths.emplace_back(path);
                ok.set_enabled(true);
            } else if (listing.is_read_only()) {
                ok.set_enabled(false);
            } else {
                chosen_paths.emplace_back(path);
                ok.set_enabled(true);
            }
            break;
        }
        case FileDialogMode::save: {
            if (listing.is_read_only() || filename_field->string_value().empty()) {
                ok.set_enabled(false);
                break;
            }
            auto path = listing.path;
            path.append_component(filename_field->string_value().c_str());
            if (path.extension().empty() && !default_extension.empty()) {
                auto name = filename_field->string_value();
                name.append(default_extension);
                path = listing.path;
                path.append_component(name.c_str());
            }
            chosen_paths.emplace_back(path);
            ok.set_enabled(true);
            break;
        }
        case FileDialogMode::open: {
            if (listing.is_read_only() || filename_field->string_value().empty()) {
                ok.set_enabled(false);
                break;
            }
            std::vector<std::string> names;
            if (!parse_file_names(filename_field->string_value().c_str(), &names)) {
                ok.set_enabled(false);
                break;
            }
            if (names.size() >= 2 && !allows_multiple) {
                ok.set_enabled(false);
                break;
            }
            FilePath path;
            auto all_exist = true;
            for (auto const& name : names) {
                path = listing.path;
                path.append_component(name.c_str());
                if (!File::path_exists(path)) {
                    ok.set_enabled(false);
                    chosen_paths.clear();
                    all_exist = false;
                    break;
                }
                chosen_paths.emplace_back(path);
            }
            if (all_exist) {
                ok.set_enabled(true);
            }
            break;
        }
        default:
            break;
        }
    }
    preview_pending = false;
    if (!has_preview || preview_view.get() == nullptr || preview_loader.get() == nullptr) {
        return;
    }
    if (chosen_paths.size() == 1) {
        preview_path = chosen_paths.front();
        preview_requested_time = static_cast<std::int32_t>(System::milliseconds());
        preview_pending = true;
        return;
    }
    preview_view->set_string_value_checked("");
    preview_view->set_image(nullptr);
}

void FileDialog::accept() {
    if (confirms_overwrite && chosen_paths.size() == 1 && !confirm_overwrite(&chosen_paths.front(), nullptr)) {
        return;
    }
    auto& recent = recent_data();
    for (auto const& path : chosen_paths) {
        if (!path.text.empty() && File::path_exists(path)) {
            recent.add(path, File::path_is_directory(path));
        }
    }
    request_close(DialogResult::accepted);
}

void FileDialog::select_favorite(std::int32_t index) {
    if (index < 0 || static_cast<std::int32_t>(favorite_list->items.size()) <= index) {
        return;
    }
    auto* const item = favorite_list->item(index);
    auto* const favorite = as_favorite_item(item->user_object.get());
    if (favorite == nullptr) {
        return;
    }
    if (current_favorite.get() != favorite) {
        current_favorite = IntrusivePointer<FavoriteItem>::retained(favorite);
    }
    if (favorite->resets_path_on_selection) {
        favorite->listing.set_path(favorite->path);
    }
    fill_list();
    refresh_directory();
}

void FileDialog::load_preview() {
    if (!has_preview || preview_view.get() == nullptr || preview_loader.get() == nullptr || preview_path.text.empty()) {
        return;
    }
    PreviewInformation information;
    JobState job;
    job.content().logs_files = false;
    static_cast<PreviewLoader*>(preview_loader.get())->read_information(job, preview_path, information);
    preview_view->set_string_value_checked("");
    IntrusivePointer<ImageBitmap> image;
    if (information.bitmap.get() != nullptr) {
        image = create_image_bitmap(information.bitmap.get());
    }
    preview_view->set_image(image.get());
}

FileDialog::FavoriteItem::FavoriteItem(FilePath const& favorite_path, bool resets_path)
    : path(favorite_path), resets_path_on_selection(resets_path) {
    listing.outdated = true;
}

FileDialog::FavoriteItem::~FavoriteItem() = default;

IntrusivePointer<FileDialog::FavoriteItem> FileDialog::create_favorite_item(char const* path, bool resets_path_on_selection) {
    FilePath favorite_path;
    favorite_path.text = path;
    return new_favorite(favorite_path, resets_path_on_selection);
}

bool FileDialog::parse_file_names(char const* file_names_text, std::vector<std::string>* names) {
    names->clear();
    std::string current;
    auto in_quotes = false;
    auto quoted_names = false;
    auto valid = true;
    if (*file_names_text == '\0') {
        return false;
    }
    for (;;) {
        auto const character = *file_names_text++;
        if (character == '\n') {
            names->clear();
            return false;
        }
        if (character == ' ' || character == '\t') {
            if (in_quotes || (!quoted_names && !current.empty())) {
                current.push_back(character);
            }
        } else if (character == '"') {
            auto const is_empty = current.empty();
            valid = is_empty;
            if (in_quotes) {
                if (!is_empty) {
                    names->push_back(current);
                    current.clear();
                }
                in_quotes = false;
                valid = true;
            } else {
                quoted_names = quoted_names || is_empty;
                in_quotes = is_empty;
            }
        } else {
            current.push_back(character);
        }
        if (*file_names_text == '\0' || !valid) {
            break;
        }
    }
    if (!valid) {
        names->clear();
        return false;
    }
    if (!quoted_names) {
        while (!current.empty() && (current.back() == ' ' || current.back() == '\t')) {
            current.pop_back();
        }
    }
    if (!current.empty() && !in_quotes) {
        names->push_back(current);
    }
    return !names->empty();
}

bool FileDialog::confirm_overwrite(FilePath const* path, bool* asked) {
    if (!File::path_exists(*path)) {
        if (asked != nullptr) {
            *asked = false;
        }
        return true;
    }
    std::string message = "The file \"";
    std::string path_text;
    path->get_text(path_text);
    message.append(path_text);
    message.append("\" already exists.\nOverwrite file?");
    auto const buttons = MessageDialogFlag::yes_no | MessageDialogFlag::question_icon;
    auto const answer = MessageDialog::show_modal("Overwrite file?", message.c_str(), &buttons);
    if (asked != nullptr) {
        *asked = true;
    }
    return answer == DialogResult::answered_yes;
}
}
