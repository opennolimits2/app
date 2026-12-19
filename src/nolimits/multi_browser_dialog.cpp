#include "nolimits/multi_browser.hpp"

#include "engine/allege.hpp"
#include "engine/display_mode.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/abstract_preview_image_manager.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/check_box_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_default_paths.hpp"
#include "engine/gui/gui_button_view.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event_callback.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_recent_data.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/gui/preview_image_manager_impl.hpp"
#include "engine/gui/preview_information.hpp"
#include "engine/gui/preview_loader.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/gui/splitter_view.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/job_state.hpp"
#include "engine/ref_object.hpp"
#include "engine/renderer.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/editor_panel_guards.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser_entry.hpp"
#include "nolimits/multi_browser_file_system_category.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/multi_browser_library_category.hpp"
#include "nolimits/multi_browser_list_entry.hpp"
#include "nolimits/multi_browser_recent_or_favorites_category.hpp"
#include "nolimits/multi_browser_search_matcher.hpp"
#include "nolimits/multi_browser_search_results_category.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/recent_folder_user_object.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {
constexpr std::int32_t file_system_category_type = -3;
constexpr std::int32_t base_category_type = 1;
constexpr std::size_t search_result_limit = 1000;
}

MultiBrowserDialog::MultiBrowserDialog(engine::FilePath const& settings_file) : settings_path(settings_file) {
    detached_recent_category = std::make_unique<MultiBrowserRecentOrFavoritesCategory>(false);
    detached_favorites_category = std::make_unique<MultiBrowserRecentOrFavoritesCategory>(true);
    icon_loader.reset(new engine::gui::BitmapPreviewLoader(false));
    shows_recent_folders = false;
    search_results = std::make_unique<MultiBrowserSearchResultsCategory>();
    auto const display_mode = engine::Renderer::instance()->get_current_display_mode();
    auto const row_count = display_mode.height / 24;
    preview_image_manager.reset(new engine::gui::PreviewImageManagerImpl(static_cast<std::uint32_t>(row_count > 1 ? row_count : 1)));
    preview_size_fraction = 0.10344828f;
    preview_size = preview_size_for(preview_size_fraction, true);
    std::int32_t const spacing = 0x18;
    engine::gui::scale_value(spacing, scaled_spacing);
    if (!settings_path.text.empty()) {
        engine::JobState job;
        load_settings(job);
    }
    set_fires_update_events(true);
}

MultiBrowserDialog::~MultiBrowserDialog() {
    if (child_window != nullptr && child_window->shown && !child_window->fading_out) {
        child_window->hide();
    }
    child_window.reset();
    preview_loader.reset();
    while (!categories.empty()) {
        categories.pop_back();
    }
}

void MultiBrowserDialog::clear_previews() {
    if (preview_image_manager != nullptr) {
        preview_image_manager->clear_tasks(false);
    }
}

bool MultiBrowserDialog::load(engine::JobState& job) {
    engine::FilePath const path("base:data/gui/multibrowserwindow.xml");
    auto const loaded = engine::gui::Dialog::load(job, path, true);
    if (auto search_field = find_text_field_view("search.textfield"); search_field != nullptr) {
        search_field->set_shows_search_icon(true);
        search_field->set_keeps_value_on_focus_loss(true);
    }
    auto const set_icon = [this](char const* identifier, char const* icon_path, bool adjusts_for_dark_skin) {
        auto button = find_button_view(identifier);
        if (button == nullptr) {
            return;
        }
        button->set_button_view_icon(engine::FilePath(icon_path));
        if (adjusts_for_dark_skin) {
            button->icons.set_dark_skin_adjustment(1.0f, -0.8f, 0.8f, true);
        }
        button->set_text("");
    };
    set_icon("typepath.button", "base:data/icons/type.png", true);
    set_icon("back.button", "base:data/icons/back.png", true);
    set_icon("forward.button", "base:data/icons/forward.png", true);
    set_icon("up.button", "base:data/icons/up.png", true);
    set_icon("add.button", "base:data/icons/add.png", true);
    set_icon("info.button", "base:data/skin/messagebox_info2.png", false);
    set_icon("searchpreferences.button", "base:data/icons/preferences_dots.png", true);
    apply_list_view_styles();
    if (auto const entry_list = find_list_view("entry.list"); entry_list.get() != nullptr) {
        entry_list->item_painter = [](engine::gui::Graphics* graphics, engine::gui::ListView* view, engine::gui::ListItem* item) {
            if (auto* const dialog = dynamic_cast<MultiBrowserDialog*>(view->window); dialog != nullptr) {
                dialog->paint_entry_link_arrow(graphics, *item);
            }
        };
    }
    set_centered(true);
    auto const* const screen = engine::gui::screen_size();
    auto const screen_width = std::max(screen->width, 800);
    auto const screen_height = std::max(screen->height, 600);
    if (rect.width > screen_width || rect.height > screen_height) {
        set_frame(rect.x, rect.y, std::min(rect.width, screen_width), std::min(rect.height, screen_height));
    }
    update_details_layout();
    update_path_field_layout();
    return loaded;
}

void MultiBrowserDialog::update_details_layout() {
    auto details = find_view("details.view");
    auto button = find_button_view("showdetails.button");
    auto border = find_view("main.border");
    if (details == nullptr || button == nullptr || border == nullptr) {
        return;
    }
    auto details_attachment = details->attachment;
    auto border_attachment = border->attachment;
    auto const lower = std::min(details_attachment.bottom_margin, border_attachment.bottom_margin);
    auto const higher = std::max(details_attachment.bottom_margin, border_attachment.bottom_margin);
    details_attachment.bottom_margin = show_details ? lower : higher;
    border_attachment.bottom_margin = show_details ? higher : lower;
    details->set_attachment(details_attachment);
    border->set_attachment(border_attachment);
    details->set_visible(show_details);
    button->set_text(show_details ? "Hide Details" : "Show Details");
}

void MultiBrowserDialog::update_path_field_layout() {
    auto path_field = find_view("path.textfield");
    auto border = find_view("main.border");
    if (path_field == nullptr || border == nullptr) {
        return;
    }
    path_field->set_visible(show_file_path_field);
    auto path_attachment = path_field->attachment;
    auto border_attachment = border->attachment;
    auto const lower = std::min(path_attachment.top_margin, border_attachment.top_margin);
    auto const higher = std::max(path_attachment.top_margin, border_attachment.top_margin);
    path_attachment.top_margin = show_file_path_field ? lower : higher;
    border_attachment.top_margin = show_file_path_field ? higher : lower;
    path_field->set_attachment(path_attachment);
    border->set_attachment(border_attachment);
}

void MultiBrowserDialog::apply_list_view_styles() {
    if (auto const entry_list = find_list_view("entry.list"); entry_list.get() != nullptr) {
        engine::gui::Insets const insets{
            .top = engine::gui::scaled(5),
            .left = engine::gui::scaled(3),
            .bottom = engine::gui::scaled(5),
            .right = engine::gui::scaled(5),
        };
        entry_list->set_item_insets(&insets);
        entry_list->set_main_font("larger");
        entry_list->set_info_font("standard");
    }
    if (auto const category_list = find_list_view("category.list"); category_list.get() != nullptr) {
        engine::gui::Insets const insets{
            .top = engine::gui::scaled(10),
            .left = engine::gui::scaled(10),
            .bottom = engine::gui::scaled(10),
            .right = engine::gui::scaled(10),
        };
        category_list->set_item_insets(&insets);
        category_list->set_keeps_selection(true);
        category_list->set_main_font("larger");
        category_list->set_info_font("standard");
    }
}

void MultiBrowserDialog::apply_skin_style(engine::gui::Skin* skin, engine::gui::SkinClass* skin_class, engine::gui::SkinStyle const* style) {
    engine::gui::Window::apply_skin_style(skin, skin_class, style);
    apply_list_view_styles();
}

void MultiBrowserDialog::save_settings(engine::JobState& job, bool only_when_modified) {
    if (settings_path.text.empty()) {
        return;
    }
    if (only_when_modified && !is_modified()) {
        return;
    }
    engine::XMLDocumentScope scope;
    auto& document = scope.document;
    document.latin1 = false;
    auto* const root = document.create_root("root");
    auto* const settings = root->add_tag_element("multibrowser");
    settings->add_tag_element("hideextension")->add_text_characters(hide_extension ? "true" : "false");
    settings->add_tag_element("showdetails")->add_text_characters(show_details ? "true" : "false");
    settings->add_tag_element("showfilepathfield")->add_text_characters(show_file_path_field ? "true" : "false");
    auto const product = preview_size_fraction * 232.0f;
    auto const rounding = !(product >= 0.0f) ? -0.49999988f : 0.5f;
    auto const step = static_cast<std::int32_t>(product + rounding);
    settings->add_tag_with_int32("iconsize", step > 0 ? (step < 0xe8 ? step : 0xe8) + 0x18 : 0x18);
    settings->add_tag_with_int32("curcategory", current_category_index());
    if (auto const* const recent = recent_category(); recent != nullptr) {
        for (auto const& item : recent->items) {
            settings->add_tag_element("recent")->add_text(item.path.text);
        }
    }
    if (auto const* const favorites = favorites_category(); favorites != nullptr) {
        for (auto const& item : favorites->items) {
            auto* const favorite = settings->add_tag_element("favorite");
            if (item.is_folder) {
                favorite->add_bool_attribute("folder", true);
            }
            favorite->add_text(item.path.text);
        }
    }
    std::string key;
    std::string relative_path;
    for (auto const& owned_category : categories) {
        auto* const category = owned_category.get();
        if (!category_path_setting(category, key, relative_path) || relative_path.empty()) {
            continue;
        }
        auto* const tag = settings->add_tag_element("category");
        tag->add_tag_element("name")->add_text(key);
        tag->add_tag_element("curpath")->add_text(relative_path);
    }
    document.format("  ");
    engine::FilePath fallback_path;
    settings_path.with_suffix("_previous", fallback_path);
    document.save_with_backup(job, settings_path, &fallback_path);
}

std::int32_t MultiBrowserDialog::add_category(std::unique_ptr<MultiBrowserCategory> owned, std::int32_t priority, bool select) {
    auto const index = categories.size();
    auto* const category = categories.emplace_back(std::move(owned)).get();
    category->selection_priority = priority;
    category->dialog = this;
    if (auto* const file_system = dynamic_cast<MultiBrowserFileSystemCategory*>(category);
        file_system != nullptr && !file_system->remembered_path_key.empty()) {
        auto const found = category_paths.find(file_system->remembered_path_key);
        if (found != category_paths.end() && !found->second.empty()) {
            engine::FilePath path(file_system->root);
            path.append_component(found->second.c_str());
            if (engine::File::path_exists(path)) {
                file_system->listing.set_path(path);
                file_system->listing.list();
            }
        }
    }
    if (auto const category_list = find_list_view("category.list"); category_list.get() != nullptr) {
        auto const name = category->name_text();
        category_list->insert_item(engine::gui::create_list_item(name), static_cast<std::int32_t>(index), true);
    }
    if (select) {
        current_category = category;
        category->refresh(false);
        refresh_entries();
        update_control_states();
    }
    return static_cast<std::int32_t>(index);
}

void MultiBrowserDialog::refresh_entries() {
    auto const entry_list = find_list_view("entry.list");
    if (entry_list.get() == nullptr) {
        return;
    }
    std::string display_name;
    entry_list->clear_items(false);
    entry_list->set_selection_mode(multiple_selection ? engine::gui::SelectMode::multiple : engine::gui::SelectMode::single);
    if (current_category != nullptr) {
        MultiBrowserEntryDescription description;
        auto const count = current_category->entry_count();
        for (std::int32_t index = 0; index < count; ++index) {
            description.is_folder = false;
            description.hidden = false;
            description.write_protected = false;
            description.user_entry = false;
            description.update_pending = false;
            description.name.clear();
            description.path.clear();
            description.tooltip.clear();
            description.tags.clear();
            current_category->get_entry(index, description);
            if (description.hidden) {
                continue;
            }
            if (!shows_protocol_paths && description.path.text.c_str()[0] != '/' && description.path.protocol_separator() != -1) {
                continue;
            }
            if (selected_file_filter != -1) {
                auto const* const filter = &file_filters[static_cast<std::size_t>(selected_file_filter)];
                if (!description.is_folder) {
                    if (!filter->matches(description.path)) {
                        continue;
                    }
                } else if (current_category->has_entry_filter() && !current_category->matches_entry_filter(description.path, filter)) {
                    continue;
                }
            }
            if (description.name.empty()) {
                engine::FilePath file_name;
                description.path.get_file_name(file_name.text);
                if (hide_extension && !description.is_folder) {
                    file_name.remove_extension();
                    if (file_name.text.empty()) {
                        description.path.get_file_name(file_name.text);
                    }
                }
                display_name = file_name.text;
            } else {
                display_name = description.name;
            }
            if (description.update_pending) {
                display_name.append(" (Update Pending)");
            }
            auto item = engine::gui::ListItem::create_with_text(&display_name);
            auto icon = description.is_folder ? folder_preview_image() : preview_image(&description.path);
            item->set_selected_image(icon.get(), true);
            item->set_image(icon.get(), true);
            icon.reset();
            auto const is_folder = description.is_folder;
            engine::IntrusivePointer<MultiBrowserListEntry> const entry{new MultiBrowserListEntry(description.path, index, is_folder)};
            item->set_user_object(entry.get());
            item->tooltip = description.tooltip;
            entry_list->add_item(std::move(item), false);
        }
    }
    entry_list->layout();
}

void MultiBrowserDialog::update_control_states() {
    std::string path_text;
    std::string selected_text;
    engine::IntrusivePointer<MultiBrowserListEntry> selected_entry;
    if (current_category != nullptr) {
        if (auto const entry_list = find_list_view("entry.list"); entry_list.get() != nullptr) {
            selected_entry = list_entry_at(entry_list->selected_index());
        }
    }
    if (auto const path_field = find_text_field_view("path.textfield"); path_field.get() != nullptr) {
        if (current_category != nullptr) {
            auto const text = current_category->current_path_text();
            path_field->set_string_value_checked(text.c_str());
        } else {
            path_field->set_string_value_checked("");
        }
    }
    if (auto const file_field = find_text_field_view("filepath.textfield"); file_field.get() != nullptr) {
        auto const count = selected_paths.size();
        if (count == 0) {
            file_field->set_string_value_checked("");
        } else if (count == 1) {
            selected_paths[0].get_text(path_text);
            file_field->set_string_value_checked(path_text.c_str());
        } else {
            selected_text.append("\"");
            selected_paths[0].get_text(path_text);
            selected_text.append(path_text.data(), path_text.size());
            selected_text.append("\"");
            for (std::size_t index = 1; index < count; ++index) {
                selected_text.append(" \"");
                selected_paths[index].get_text(path_text);
                selected_text.append(path_text.data(), path_text.size());
                selected_text.append("\"");
            }
            file_field->set_string_value_checked(selected_text.c_str());
        }
    }
    if (auto const ok_button = find_button_view("gui.ok"); ok_button.get() != nullptr) {
        ok_button->set_enabled(!selected_paths.empty());
    }
    auto const history_size = static_cast<std::int32_t>(history.size());
    set_view_enabled("back.button", history_index >= 1 && history_index <= history_size);
    set_view_enabled("forward.button", history_index >= -1 && history_index + 1 < history_size);
    set_view_enabled("up.button", current_category != nullptr && current_category->can_go_up());
    set_view_enabled("add.button", current_category != nullptr &&
                                       (current_category->can_create_group() || current_category->can_add_entry() ||
                                        (selected_entry != nullptr && current_category->can_add_to_favorites())));
    set_view_enabled("info.button", selected_entry != nullptr && !selected_entry->is_folder);
    if (auto const hide_extension_box = find_check_box_view("hideextension.checkbox"); hide_extension_box.get() != nullptr) {
        hide_extension_box->set_boolean_value(hide_extension);
    }
    if (auto const category_list = find_list_view("category.list"); category_list.get() != nullptr && current_category != search_results.get()) {
        std::int32_t index = -1;
        for (std::size_t position = 0; position < categories.size(); ++position) {
            if (categories[position].get() == current_category) {
                index = static_cast<std::int32_t>(position);
                break;
            }
        }
        category_list->set_selected_index(index, true);
    }
    if (auto const size_label = find_label_view("previewsize.label"); size_label.get() != nullptr) {
        char text[0x100];
        std::snprintf(text, sizeof(text), "%dpx", static_cast<std::int32_t>(preview_size));
        size_label->set_text(text);
    }
    if (auto const size_slider = find_slider_view("previewsize.slider"); size_slider.get() != nullptr) {
        size_slider->set_numeric_value(static_cast<double>(preview_size_fraction));
    }
}

void MultiBrowserDialog::remove_category(std::int32_t index) {
    if (index < 0) {
        return;
    }
    auto const position_index = static_cast<std::uint32_t>(index);
    if (position_index >= categories.size()) {
        return;
    }
    auto removed = std::move(categories[position_index]);
    if (current_category == removed.get()) {
        current_category = nullptr;
    }
    categories.erase(categories.begin() + position_index);
    removed.reset();
    if (auto const category_list = find_list_view("category.list"); category_list.get() != nullptr) {
        category_list->remove_item(index, true);
    }
    refresh_entries();
    update_control_states();
}

std::int32_t MultiBrowserDialog::first_visible_entry_index() {
    if (current_category == nullptr) {
        return -1;
    }
    auto const entry_list = find_list_view("entry.list");
    if (entry_list.get() == nullptr) {
        return -1;
    }
    engine::gui::Rect visible;
    if (!entry_list->visible_rect(&visible)) {
        return -1;
    }
    auto const last = static_cast<std::int32_t>(static_cast<std::uint32_t>(entry_list->items.size()) - 1);
    if (last < 0) {
        return -1;
    }
    std::int32_t found = -1;
    for (std::int32_t index = 0;; ++index) {
        auto const item = entry_list->item(index);
        auto const inside = item->rect.x >= visible.x && item->rect.y >= visible.y;
        if (inside) {
            found = index;
        }
        if (inside || index == last) {
            return found;
        }
    }
}

void MultiBrowserDialog::scroll_entry_visible(std::int32_t index) {
    if (index == -1 || current_category == nullptr) {
        return;
    }
    if (auto const entry_list = find_list_view("entry.list"); entry_list.get() != nullptr) {
        entry_list->scroll_item_visible(index);
    }
}

void MultiBrowserDialog::reload_current_category() {
    std::int32_t index = -1;
    if (current_category != nullptr) {
        if (auto const entry_list = find_list_view("entry.list"); entry_list.get() != nullptr) {
            index = entry_list->selected_index();
        }
        if (index == -1) {
            index = first_visible_entry_index();
        }
        current_category->refresh(true);
    }
    refresh_entries();
    update_control_states();
    if (index != -1) {
        scroll_entry_visible(index);
    }
}

void MultiBrowserDialog::read_dialog_settings(engine::XMLTagElement const* root_tag) {
    if (root_tag == nullptr || root_tag->name != "root") {
        return;
    }
    auto browsers = root_tag->tag_elements("multibrowser");
    auto const* settings = browsers.next();
    if (settings == nullptr) {
        return;
    }
    auto iterator = settings->tag_elements("hideextension");
    if (auto const* element = iterator.next()) {
        if (auto const* text = element->text()) {
            hide_extension = engine::compare_case_insensitive_utf8(text->c_str(), "true") == 0;
        }
    }
    iterator = settings->tag_elements("showdetails");
    if (auto const* element = iterator.next()) {
        if (auto const* text = element->text()) {
            show_details = engine::compare_case_insensitive_utf8(text->c_str(), "true") == 0;
        }
    }
    iterator = settings->tag_elements("showfilepathfield");
    if (auto const* element = iterator.next()) {
        if (auto const* text = element->text()) {
            show_file_path_field = engine::compare_case_insensitive_utf8(text->c_str(), "true") == 0;
        }
    }
    iterator = settings->tag_elements("iconsize");
    if (auto const* element = iterator.next()) {
        if (auto const* text = element->text()) {
            auto size = engine::to_int32(text->c_str());
            size = size < 0x100 ? size : 0x100;
            size = size > 0x18 ? size : 0x18;
            preview_size_fraction = static_cast<float>(size - 0x18) / 232.0f;
            preview_size = preview_size_for(preview_size_fraction, true);
        }
    }
    iterator = settings->tag_elements("curcategory");
    if (auto const* element = iterator.next()) {
        if (auto const* text = element->text()) {
            selected_category_setting = engine::to_int32(text->c_str());
        }
    }
    iterator = settings->tag_elements("recent");
    while (auto const* element = iterator.next()) {
        if (auto const* text = element->text()) {
            append_recent_path(engine::FilePath(*text));
        }
    }
    iterator = settings->tag_elements("favorite");
    while (auto const* element = iterator.next()) {
        if (auto const* text = element->text()) {
            auto is_folder = false;
            element->get_bool_attribute("folder", is_folder);
            add_favorite(engine::FilePath(*text), is_folder);
        }
    }
    std::string name;
    std::string current_path;
    iterator = settings->tag_elements("category");
    while (auto const* element = iterator.next()) {
        if (!element->get_tag_text("name", name) || name.empty()) {
            continue;
        }
        if (!element->get_tag_text("curpath", current_path) || current_path.empty()) {
            continue;
        }
        category_paths.try_emplace(name, current_path);
    }
}

std::int32_t MultiBrowserDialog::current_category_index() const {
    auto const count = categories.size();
    ASSERT(count < std::size_t(INT32_MAX));
    for (std::size_t index = 0; index < count; ++index) {
        if (categories[index].get() == current_category) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

std::int32_t MultiBrowserDialog::category_index_of_type(std::int32_t category_type) const {
    if (category_type == 0) {
        return -1;
    }
    auto const count = categories.size();
    for (std::size_t index = 0; index < count; ++index) {
        if (categories[index]->type == category_type) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

MultiBrowserCategory* MultiBrowserDialog::category_at(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const count = categories.size();
    ASSERT_VECTOR_INDEX(position, count);
    return categories[position].get();
}

void MultiBrowserDialog::clear_modified() {
    if (modified) {
        modified = false;
    }
}

void MultiBrowserDialog::load_settings(engine::JobState& job_state) {
    category_paths.clear();
    auto const& path = settings_path;
    if (!path.text.empty()) {
        engine::XMLDocument document;
        auto not_found = false;
        engine::FilePath fallback_path;
        path.with_suffix("_previous", fallback_path);
        auto error = document.load_with_fallback(job_state, path, not_found, &fallback_path);
        if (error != nullptr) {
            if (!not_found) {
                job_state.add_load_error(error);
            }
            error.reset();
        } else {
            read_dialog_settings(document.root.get());
        }
    }
    if (modified) {
        modified = false;
    }
}

bool MultiBrowserDialog::category_path_setting(MultiBrowserCategory* category, std::string& key, std::string& relative_path) const {
    if (category == nullptr) {
        return false;
    }
    auto const* file_system = dynamic_cast<MultiBrowserFileSystemCategory*>(category);
    if (file_system == nullptr || file_system->remembered_path_key.empty()) {
        return false;
    }
    engine::FilePath relative;
    if (!file_system->listing.path.make_relative(file_system->root, relative, false)) {
        return false;
    }
    key = file_system->remembered_path_key;
    relative_path = relative.text;
    return true;
}

bool MultiBrowserDialog::is_modified() const {
    if (modified) {
        return true;
    }
    std::string key;
    std::string relative_path;
    for (auto const& owned_category : categories) {
        auto* const category = owned_category.get();
        if (!category_path_setting(category, key, relative_path)) {
            continue;
        }
        auto const found = category_paths.find(key);
        if (found == category_paths.end()) {
            if (!relative_path.empty()) {
                return true;
            }
            continue;
        }
        if (found->second != relative_path) {
            return true;
        }
    }
    return false;
}

MultiBrowserRecentOrFavoritesCategory* MultiBrowserDialog::recent_category() const {
    if (detached_recent_category != nullptr) {
        return detached_recent_category.get();
    }
    for (auto const& category : categories) {
        auto* const recent = dynamic_cast<MultiBrowserRecentOrFavoritesCategory*>(category.get());
        if (recent != nullptr && !recent->favorites) {
            return recent;
        }
    }
    return nullptr;
}

MultiBrowserRecentOrFavoritesCategory* MultiBrowserDialog::favorites_category() const {
    if (detached_favorites_category != nullptr) {
        return detached_favorites_category.get();
    }
    for (auto const& category : categories) {
        auto* const favorites = dynamic_cast<MultiBrowserRecentOrFavoritesCategory*>(category.get());
        if (favorites != nullptr && favorites->favorites) {
            return favorites;
        }
    }
    return nullptr;
}

bool MultiBrowserDialog::add_favorite(engine::FilePath const& path, bool is_folder) {
    auto* const favorites = favorites_category();
    if (favorites == nullptr) {
        return false;
    }
    remove_favorite(path);
    favorites->items.push_back({.path = path, .is_folder = is_folder});
    modified = true;
    return true;
}

void MultiBrowserDialog::remove_favorite(engine::FilePath const& path) {
    auto* const favorites = favorites_category();
    if (favorites != nullptr && favorites->remove_path(path)) {
        modified = true;
    }
}

void MultiBrowserDialog::append_recent_path(engine::FilePath const& path) {
    auto* const recent = recent_category();
    if (recent == nullptr) {
        return;
    }
    remove_recent(path);
    if (recent->items.size() < 12) {
        recent->items.push_back({.path = path});
    }
    modified = true;
}

void MultiBrowserDialog::add_recent_path(engine::FilePath const& path) {
    if (auto* const recent = recent_category(); recent != nullptr) {
        remove_recent(path);
        recent->items.insert(recent->items.begin(), MultiBrowserRecentOrFavoritesItem{.path = path});
        if (recent->items.size() > 12) {
            recent->items.erase(recent->items.begin() + 12, recent->items.end());
        }
    }
    if ((path.text.c_str()[0] == '/' || path.protocol_separator() == -1) && engine::File::path_exists(path)) {
        auto const directory = engine::File::path_is_directory(path);
        engine::gui::recent_data().add(path, directory);
    }
    modified = true;
}

void MultiBrowserDialog::remove_recent(engine::FilePath const& path) {
    auto* const recent = recent_category();
    if (recent != nullptr && recent->remove_path(path)) {
        modified = true;
    }
}

void MultiBrowserDialog::clear_recent_paths() {
    auto* const recent = recent_category();
    if (recent == nullptr) {
        return;
    }
    recent->items.clear();
    modified = true;
}

std::int32_t MultiBrowserDialog::recent_path_count() const {
    auto const* const recent = recent_category();
    if (recent == nullptr) {
        return 0;
    }
    auto const count = recent->items.size();
    ASSERT(count < std::size_t(INT32_MAX));
    return static_cast<std::int32_t>(count);
}

void MultiBrowserDialog::get_recent_path(std::int32_t index, engine::FilePath& path) const {
    auto const* const recent = recent_category();
    if (recent == nullptr || index < 0) {
        return;
    }
    auto const count = recent->items.size();
    ASSERT(count < std::size_t(INT32_MAX));
    if (static_cast<std::size_t>(index) >= count) {
        return;
    }
    path.assign(recent->items[static_cast<std::size_t>(index)].path);
}

bool MultiBrowserDialog::file_filters_match(engine::FilePath const& path) const {
    for (auto const& filter : file_filters) {
        if (filter.matches(path)) {
            return true;
        }
    }
    return false;
}

void MultiBrowserDialog::setup(char const* title, char const* file_filter, char const* browser_identifier, engine::RefObject* loader) {
    set_title_text(title);
    set_file_filters(file_filter);
    default_path_identifier.assign(browser_identifier);
    if (preview_loader.get() == loader) {
        return;
    }
    preview_loader = engine::IntrusivePointer<engine::RefObject>::retained(loader);
}

void MultiBrowserDialog::add_file_system_category(std::int32_t priority, bool select, char const* name, engine::FilePath const& root,
                                                    std::int32_t category_type) {
    engine::FilePath directory;
    auto const* source = &root;
    if (root.text.empty()) {
        source = engine::gui::GuiDefaultPaths::instance().get_default_path(default_path_identifier.c_str(), directory) ? &root : &default_browser_directory();
    }
    directory.assign(*source);
    auto const has_root = !root.text.empty();
    auto created = std::make_unique<MultiBrowserFileSystemCategory>(name, directory, true, has_root, has_root);
    created->type = category_type;
    add_category(std::move(created), priority, select);
}

void MultiBrowserDialog::add_recent_category(std::int32_t priority, bool select) {
    if (detached_recent_category == nullptr) {
        return;
    }
    detached_recent_category->type = -1;
    add_category(std::move(detached_recent_category), priority, select);
}

void MultiBrowserDialog::add_favorites_category(std::int32_t priority, bool select) {
    if (category_index_of_type(-2) != -1 || detached_favorites_category == nullptr) {
        return;
    }
    detached_favorites_category->type = -2;
    add_category(std::move(detached_favorites_category), priority, select);
}

std::int32_t MultiBrowserDialog::add_library_category(MultiBrowserLibrary* library, char const* path, std::int32_t priority, bool select) {
    return add_category(std::make_unique<MultiBrowserLibraryCategory>(library, path), priority, select);
}

void MultiBrowserDialog::select_default_category() {
    auto const count = categories.size();
    ASSERT(count < std::size_t(INT32_MAX));
    if (static_cast<std::uint32_t>(count) == 0) {
        return;
    }
    std::int32_t best = -1;
    std::int32_t best_priority = 0;
    for (std::size_t index = 0; index < static_cast<std::uint32_t>(count); ++index) {
        auto const priority = categories[index]->selection_priority;
        if (best == -1 || priority > best_priority) {
            best = static_cast<std::int32_t>(index);
            best_priority = priority;
        }
    }
    if (best < 0 || count <= static_cast<std::uint32_t>(best)) {
        return;
    }
    if (current_category_index() != best) {
        select_category_index(best);
    }
    if (selected_category_setting != best) {
        modified = true;
    }
}

void MultiBrowserDialog::select_category(std::int32_t index) {
    if (index < 0 || categories.size() <= static_cast<std::uint32_t>(index)) {
        return;
    }
    if (current_category_index() != index) {
        select_category_index(index);
    }
    if (selected_category_setting != index) {
        modified = true;
    }
}

void MultiBrowserDialog::select_remembered_category() {
    auto const index = selected_category_setting;
    if (index < 0 || categories.size() <= static_cast<std::uint32_t>(index)) {
        select_default_category();
        return;
    }
    if (current_category_index() == index) {
        return;
    }
    select_category_index(index);
    if (selected_category_setting != index) {
        modified = true;
    }
}

void MultiBrowserDialog::set_shows_protocol_paths(bool shows) {
    if (shows_protocol_paths == shows) {
        return;
    }
    shows_protocol_paths = shows;
    refresh_entries();
    update_control_states();
}

void MultiBrowserDialog::go_up() {
    if (current_category == nullptr || !current_category->go_up()) {
        return;
    }
    record_location();
    refresh_entries();
    update_control_states();
}

void MultiBrowserDialog::record_location() {
    if (navigating_history) {
        return;
    }
    MultiBrowserLocation location;
    if (search_results != nullptr && current_category == search_results.get()) {
        location.search_query = search_results->query;
    } else {
        auto const found = std::find_if(categories.begin(), categories.end(),
                                        [this](std::unique_ptr<MultiBrowserCategory> const& category) { return category.get() == current_category; });
        if (current_category == nullptr || found == categories.end()) {
            return;
        }
        location.category_index = static_cast<std::int32_t>(found - categories.begin());
        location.path.assign(current_category->location());
    }
    auto const history_size = static_cast<std::int32_t>(history.size());
    if (history_index >= 0 && history_index < history_size) {
        auto const& current = history[static_cast<std::size_t>(history_index)];
        if (current.category_index == location.category_index && current.search_query == location.search_query &&
            current.path.compare_case_insensitive(location.path) == 0) {
            return;
        }
    }
    ++history_index;
    history.resize(static_cast<std::size_t>(history_index));
    history.push_back(std::move(location));
    if (history.size() > 100) {
        history.erase(history.begin());
        --history_index;
    }
}

void MultiBrowserDialog::apply_location(MultiBrowserLocation const& location) {
    FlagGuard guard(navigating_history);
    if (!location.search_query.empty() || location.category_index == -1) {
        run_search(location.search_query);
        return;
    }
    if (location.category_index >= 0 && static_cast<std::size_t>(location.category_index) < categories.size()) {
        if (current_category_index() != location.category_index) {
            select_category_index(location.category_index);
        }
        if (selected_category_setting != location.category_index) {
            modified = true;
        }
    }
    if (current_category == nullptr) {
        return;
    }
    current_category->set_location(location.path);
    refresh_entries();
    update_control_states();
}

void MultiBrowserDialog::go_back() {
    if (history_index < 1 || static_cast<std::size_t>(history_index) > history.size()) {
        return;
    }
    --history_index;
    apply_location(history[static_cast<std::size_t>(history_index)]);
}

void MultiBrowserDialog::go_forward() {
    if (history_index < -1 || static_cast<std::size_t>(history_index + 1) >= history.size()) {
        return;
    }
    ++history_index;
    apply_location(history[static_cast<std::size_t>(history_index)]);
}

void MultiBrowserDialog::open_folder_in_file_system(engine::FilePath const& folder) {
    if (!engine::File::path_exists(folder) || !engine::File::path_is_directory(folder)) {
        return;
    }
    auto const found = std::find_if(categories.begin(), categories.end(),
                                    [](std::unique_ptr<MultiBrowserCategory> const& category) { return category->type == file_system_category_type; });
    if (found == categories.end()) {
        return;
    }
    auto* const file_system = dynamic_cast<MultiBrowserFileSystemCategory*>(found->get());
    if (file_system == nullptr) {
        return;
    }
    select_category_index(static_cast<std::int32_t>(found - categories.begin()));
    file_system->listing.set_path(folder);
    file_system->listing.list();
    file_system->refresh(false);
    refresh_entries();
    update_control_states();
}

void MultiBrowserDialog::open_typed_path() {
    std::string typed_text;
    if (!get_view_string("path.textfield", &typed_text)) {
        return;
    }
    engine::trim(typed_text);
    if (typed_text.empty()) {
        return;
    }
    auto lowered_text = typed_text;
    engine::to_lower(lowered_text);
    std::vector<MultiBrowserCategory*> prefixed_categories;
    if (search_results != nullptr) {
        prefixed_categories.push_back(search_results.get());
    }
    for (auto const& category : categories) {
        prefixed_categories.push_back(category.get());
    }
    for (auto* const category : prefixed_categories) {
        if (dynamic_cast<MultiBrowserFileSystemCategory*>(category) != nullptr) {
            continue;
        }
        std::string prefix = category->path_prefix();
        if (prefix.empty()) {
            continue;
        }
        engine::to_lower(prefix);
        if (!engine::starts_with(lowered_text.c_str(), prefix.c_str())) {
            continue;
        }
        typed_text.erase(0, prefix.size());
        if (category == search_results.get()) {
            run_search(engine::trimmed(typed_text));
            return;
        }
        std::replace(typed_text.begin(), typed_text.end(), '\\', '/');
        if (!typed_text.empty() && typed_text.front() == '/') {
            typed_text.erase(0, 1);
        }
        auto const found = std::find_if(categories.begin(), categories.end(),
                                        [category](std::unique_ptr<MultiBrowserCategory> const& candidate) { return candidate.get() == category; });
        select_category_index(found == categories.end() ? -1 : static_cast<std::int32_t>(found - categories.begin()));
        category->set_location(engine::FilePath(typed_text));
        refresh_entries();
        update_control_states();
        return;
    }
    engine::FilePath const typed(typed_text);
    if (typed.text.empty() || typed.text.front() != '/' || !engine::File::path_exists(typed)) {
        return;
    }
    auto const count = static_cast<std::int32_t>(categories.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const category = categories[static_cast<std::size_t>(index)].get();
        if (dynamic_cast<MultiBrowserFileSystemCategory*>(category) == nullptr ||
            engine::compare_case_insensitive_utf8(category->current_path_text().c_str(), typed.text.c_str()) != 0) {
            continue;
        }
        {
            FlagGuard const navigating(navigating_history);
            select_category_index(index);
        }
        record_location();
        refresh_entries();
        update_control_states();
        return;
    }
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const category = categories[static_cast<std::size_t>(index)].get();
        if (!category->has_file_system_type()) {
            continue;
        }
        auto* const file_system = dynamic_cast<MultiBrowserFileSystemCategory*>(category);
        if (file_system == nullptr) {
            return;
        }
        {
            FlagGuard const navigating(navigating_history);
            select_category_index(index);
            file_system->set_location(typed);
            file_system->refresh(false);
        }
        record_location();
        refresh_entries();
        update_control_states();
        return;
    }
}

void MultiBrowserDialog::run_search(std::string const& query) {
    auto search_text = query;
    if (current_category != nullptr && current_category == search_results.get() && search_origin_category_index != -1) {
        FlagGuard const keeps_text(keeps_search_text);
        FlagGuard const navigating(navigating_history);
        auto const origin = search_origin_category_index;
        if (origin >= 0 && static_cast<std::size_t>(origin) < categories.size()) {
            if (current_category_index() != origin) {
                select_category_index(origin);
            }
            if (origin != selected_category_setting) {
                modified = true;
            }
        }
    }
    if (search_text.empty()) {
        return;
    }
    std::vector<std::string> query_words;
    MultiBrowserSearchMatcher::split_words(search_text, query_words);
    std::vector<MultiBrowserEntryDescription> results;
    if (!query_words.empty()) {
        engine::gui::FileFilter const* file_filter = nullptr;
        if (selected_file_filter >= 0 && static_cast<std::size_t>(selected_file_filter) < file_filters.size()) {
            file_filter = &file_filters[static_cast<std::size_t>(selected_file_filter)];
        }
        auto const shows_wait_cursor = engine::gui::is_initialized();
        if (shows_wait_cursor) {
            engine::gui::SystemCursor::push_wait();
        }
        std::vector<MultiBrowserCategory*> searched;
        auto const first_category = [this](auto const& matches) -> MultiBrowserCategory* {
            for (auto const& category : categories) {
                if (matches(category.get())) {
                    return category.get();
                }
            }
            return nullptr;
        };
        auto const add_searched = [&searched](MultiBrowserCategory* category) {
            if (category != nullptr) {
                searched.push_back(category);
            }
        };
        if (search_scope == MultiBrowserSearchScope::current_only) {
            add_searched(current_category);
        } else if (search_scope == MultiBrowserSearchScope::all_categories) {
            for (auto const& category : categories) {
                searched.push_back(category.get());
            }
        } else {
            add_searched(first_category([](MultiBrowserCategory* category) { return dynamic_cast<MultiBrowserLibraryCategory*>(category) != nullptr; }));
            add_searched(first_category([](MultiBrowserCategory* category) { return category->type == base_category_type; }));
            add_searched(first_category([](MultiBrowserCategory* category) {
                auto const* const favorites = dynamic_cast<MultiBrowserRecentOrFavoritesCategory*>(category);
                return favorites != nullptr && favorites->favorites;
            }));
            if (std::find(searched.begin(), searched.end(), current_category) == searched.end()) {
                add_searched(current_category);
            }
        }
        std::vector<engine::IntrusivePointer<engine::RefObject>> scans;
        scans.reserve(searched.size());
        for (auto* const category : searched) {
            scans.push_back(category->start_search());
        }
        for (std::size_t position = 0; position < searched.size(); ++position) {
            if (scans[position] == nullptr) {
                searched[position]->search(nullptr, results, query_words, file_filter);
            }
        }
        for (std::size_t position = 0; position < searched.size(); ++position) {
            if (scans[position] != nullptr) {
                searched[position]->search(scans[position].get(), results, query_words, file_filter);
            }
        }
        scans.clear();
        if (shows_wait_cursor) {
            engine::gui::SystemCursor::pop_wait();
        }
    }
    for (auto position = results.size(); position > 1;) {
        --position;
        for (std::size_t earlier = 0; earlier < position; ++earlier) {
            if (results[earlier].path.compare_case_insensitive(results[position].path) == 0) {
                results.erase(results.begin() + static_cast<std::ptrdiff_t>(position));
                break;
            }
        }
    }
    std::sort(results.begin(), results.end(), [](MultiBrowserEntryDescription const& left, MultiBrowserEntryDescription const& right) { return left.score > right.score; });
    if (results.size() > search_result_limit) {
        results.resize(search_result_limit);
    }
    if (!results.empty()) {
        auto const lowest_score = results.front().score * 0.01f;
        while (results.back().score < lowest_score) {
            results.pop_back();
        }
    }
    if (search_results == nullptr) {
        return;
    }
    search_origin_category_index = current_category_index();
    FlagGuard const keeps_text(keeps_search_text);
    set_view_integer("category.list", -1);
    search_results->results = std::move(results);
    search_results->query = query;
    current_category = search_results.get();
    record_location();
    refresh_entries();
    update_control_states();
}

void MultiBrowserDialog::search_from_field() {
    std::string text;
    get_view_string("search.textfield", &text);
    run_search(engine::trimmed(text));
}

void MultiBrowserDialog::show_search_scope_menu() {
    auto const first_name = [this](auto const& matches) -> char const* {
        for (auto const& category : categories) {
            if (matches(category.get())) {
                return category->name_text();
            }
        }
        return nullptr;
    };
    std::string related_names;
    auto const append_name = [&related_names](char const* name) {
        if (name == nullptr) {
            return;
        }
        if (!related_names.empty()) {
            related_names.append(" & ");
        }
        related_names.append(name);
    };
    append_name(first_name([](MultiBrowserCategory* category) { return dynamic_cast<MultiBrowserLibraryCategory*>(category) != nullptr; }));
    append_name(first_name([](MultiBrowserCategory* category) { return category->type == base_category_type; }));
    append_name(first_name([](MultiBrowserCategory* category) {
        auto const* const favorites = dynamic_cast<MultiBrowserRecentOrFavoritesCategory*>(category);
        return favorites != nullptr && favorites->favorites;
    }));
    engine::IntrusivePointer<engine::gui::MenuItemMenu> const menu{new engine::gui::MenuItemMenu()};
    if (!related_names.empty()) {
        auto* const related_item = menu->add_text_item(("Search Current & " + related_names).c_str()).item;
        related_item->checked = search_scope == MultiBrowserSearchScope::current_and_related;
        related_item->action = [this] { search_scope = MultiBrowserSearchScope::current_and_related; };
    }
    auto* const current_item = menu->add_text_item("Search Current Category only").item;
    current_item->checked = search_scope == MultiBrowserSearchScope::current_only ||
                            (related_names.empty() && search_scope == MultiBrowserSearchScope::current_and_related);
    current_item->action = [this] { search_scope = MultiBrowserSearchScope::current_only; };
    auto* const all_item = menu->add_text_item("Search All Categories").item;
    all_item->checked = search_scope == MultiBrowserSearchScope::all_categories;
    all_item->action = [this] { search_scope = MultiBrowserSearchScope::all_categories; };
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    pop_up.show(0, nullptr);
}

void MultiBrowserDialog::show_add_menu() {
    if (current_category == nullptr) {
        return;
    }
    engine::IntrusivePointer<MultiBrowserListEntry> selected_entry;
    if (current_category->can_add_to_favorites()) {
        selected_entry = list_entry_at(selected_list_index());
    }
    engine::IntrusivePointer<engine::gui::MenuItemMenu> const menu{new engine::gui::MenuItemMenu()};
    std::int32_t create_index = -2;
    std::int32_t add_index = -2;
    std::int32_t favorites_index = -2;
    if (current_category->can_create_group()) {
        create_index = static_cast<std::int32_t>(menu->add_text_item(current_category->create_group_label()).index);
    }
    if (current_category->can_add_entry()) {
        add_index = static_cast<std::int32_t>(menu->add_text_item(current_category->add_entry_label()).index);
    }
    if (selected_entry != nullptr) {
        auto* const favorites = favorites_category();
        auto const already_favorite = favorites != nullptr && favorites->has_path(selected_entry->path);
        auto const favorites_item = menu->add_text_item(already_favorite ? "Added to Favorites" : "Add to Favorites");
        static_cast<engine::gui::GUIObject*>(favorites_item.item)->set_enabled(!already_favorite);
        favorites_index = static_cast<std::int32_t>(favorites_item.index);
    }
    if (menu->items.empty()) {
        return;
    }
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    auto const chosen = pop_up.show(0, nullptr);
    if (chosen == -1) {
        return;
    }
    if (chosen == create_index) {
        if (current_category != nullptr && current_category->create_group()) {
            refresh_entries();
        }
    } else if (chosen == add_index) {
        add_entry_with_file_chooser();
    } else if (chosen == favorites_index) {
        add_selected_entry_to_favorites();
    }
}

void MultiBrowserDialog::reload_changed_directory(std::int32_t time) {
    if (time < next_change_check_time) {
        return;
    }
    next_change_check_time = time + 1000;
    auto* const file_system = dynamic_cast<MultiBrowserFileSystemCategory*>(current_category);
    if (file_system == nullptr || !file_system->directory_changed()) {
        return;
    }
    reload_current_category();
}

void MultiBrowserDialog::update(std::int32_t time) {
    if (shown == 0 || fading_out != 0 || preview_image_manager == nullptr) {
        return;
    }
    reload_changed_directory(time);
    if (!preview_image_manager->take_results_available()) {
        return;
    }
    invalidate(true, nullptr);
}

bool MultiBrowserDialog::handle_window_event(engine::gui::Window*, engine::gui::WindowEvent type, std::int32_t, engine::gui::Variant const*,
                                               engine::gui::Variant const*) {
    if (type == engine::gui::WindowEvent::rect_changed) {
        layout_category_list();
    } else if (type == engine::gui::WindowEvent::close_requested) {
        close_requested = true;
    }
    return false;
}

void MultiBrowserDialog::help_requested() {
    HelpBrowser::open_page("pages/filebrowser.html");
}

std::int32_t MultiBrowserDialog::preview_size_for(float fraction, bool scaled) const {
    std::int32_t minimum = 0x18;
    std::int32_t maximum = 0x100;
    if (scaled) {
        engine::gui::scale_value(minimum, minimum);
        engine::gui::scale_value(maximum, maximum);
    }
    auto const product = static_cast<float>(maximum - minimum) * fraction;
    auto const rounding = !(product >= 0.0f) ? -0.49999988f : 0.5f;
    auto const step = static_cast<std::int32_t>(product + rounding);
    auto const bounded = minimum + step < maximum ? minimum + step : maximum;
    return step > 0 ? bounded : minimum;
}

namespace {
constexpr std::size_t RECENT_FOLDER_LIMIT = 5;

constexpr std::size_t RECENT_FOLDER_NAME_LIMIT = 0x15;

constexpr std::size_t RECENT_FOLDER_NAME_LENGTH = 0x11;
}

engine::IntrusivePointer<engine::RefObject>& MultiBrowserDialog::folder_image_slot() {
    return cached_folder_icon;
}

engine::IntrusivePointer<engine::RefObject>& MultiBrowserDialog::category_image_slot() {
    return cached_category_icon;
}

engine::IntrusivePointer<engine::RefObject>& MultiBrowserDialog::no_preview_image_slot() {
    return cached_file_icon;
}

engine::IntrusivePointer<engine::gui::Window>& MultiBrowserDialog::info_window_slot() {
    return child_window;
}

engine::gui::BitmapPreviewLoader* MultiBrowserDialog::bitmap_preview_loader() const {
    return static_cast<engine::gui::BitmapPreviewLoader*>(preview_loader.get());
}

std::int32_t MultiBrowserDialog::selected_list_index() {
    auto list = find_list_view("entry.list");
    if (list.get() == nullptr) {
        return -2;
    }
    return list->selected_index();
}

void MultiBrowserDialog::remember_category_directories() {
    if (default_path_identifier.empty()) {
        return;
    }
    for (auto const& owned_category : categories) {
        auto* const category = owned_category.get();
        if (category == nullptr) {
            continue;
        }
        auto* const file_system_category = dynamic_cast<MultiBrowserFileSystemCategory*>(category);
        if (file_system_category == nullptr || file_system_category->shows_root || file_system_category->resets_to_root) {
            continue;
        }
        engine::gui::GuiDefaultPaths::instance().remember_default_path(default_path_identifier, file_system_category->listing.path);
    }
}

void MultiBrowserDialog::select_category_index(std::int32_t index) {
    if (index < -1) {
        return;
    }
    if (!keeps_search_text) {
        set_view_string("search.textfield", "");
    }
    MultiBrowserCategory* category = nullptr;
    if (index != -1) {
        if (static_cast<std::uint32_t>(index) >= categories.size()) {
            auto list = find_list_view("category.list");
            if (list.get() == nullptr || static_cast<std::int32_t>(list->items.size()) <= index) {
                return;
            }
            auto item = list->item(index);
            auto* const user_object = item->user_object.get();
            if (user_object == nullptr) {
                return;
            }
            auto* const recent_folder = dynamic_cast<RecentFolderUserObject*>(user_object);
            if (recent_folder == nullptr) {
                return;
            }
            std::size_t folder_category_index = 0;
            while (folder_category_index < categories.size() && !categories[folder_category_index]->has_file_system_type()) {
                ++folder_category_index;
            }
            if (folder_category_index == categories.size()) {
                return;
            }
            auto* const folder_category = category_at(static_cast<std::int32_t>(folder_category_index));
            if (folder_category == nullptr) {
                return;
            }
            auto* const file_system_category = dynamic_cast<MultiBrowserFileSystemCategory*>(folder_category);
            if (file_system_category == nullptr) {
                return;
            }
            file_system_category->listing.set_path(recent_folder->path);
            file_system_category->listing.list();
            select_category_index(static_cast<std::int32_t>(folder_category_index));
            list->selected_index();
            refresh_entries();
            update_control_states();
            return;
        }
        category = categories[static_cast<std::uint32_t>(index)].get();
    }
    if (selected_category_setting != index) {
        modified = true;
    }
    if (category == current_category) {
        return;
    }
    current_category = category;
    if (category != nullptr) {
        category->reset_path();
        current_category->refresh(false);
    }
    record_location();
    refresh_entries();
    update_control_states();
}

void MultiBrowserDialog::select_library_path(char const* path) {
    auto const count = categories.size();
    ASSERT(count < std::size_t(INT32_MAX));
    for (std::size_t index = 0; index < count; ++index) {
        auto* const category = categories[index].get();
        if (category == nullptr) {
            continue;
        }
        auto* const library_category = dynamic_cast<MultiBrowserLibraryCategory*>(category);
        if (library_category == nullptr) {
            continue;
        }
        select_category(static_cast<std::int32_t>(index));
        library_category->path.assign_text(path);
        library_category->current_group();
        update_control_states();
        return;
    }
}

engine::IntrusivePointer<MultiBrowserListEntry> MultiBrowserDialog::list_entry_at(std::int32_t index) {
    engine::IntrusivePointer<MultiBrowserListEntry> result;
    if (current_category == nullptr) {
        return result;
    }
    auto list = find_list_view("entry.list");
    if (index < 0 || list.get() == nullptr || static_cast<std::int32_t>(list->items.size()) <= index) {
        return result;
    }
    auto item = list->item(index);
    auto* const user_object = item->user_object.get();
    if (user_object == nullptr) {
        return result;
    }
    auto* const entry = as_list_entry(user_object);
    if (entry == nullptr) {
        return result;
    }
    result = engine::IntrusivePointer<MultiBrowserListEntry>::retained(entry);
    return result;
}

void MultiBrowserDialog::remove_selected_entries() {
    if (current_category == nullptr) {
        return;
    }
    auto list = find_list_view("entry.list");
    if (list.get() == nullptr) {
        return;
    }
    std::vector<std::int32_t> selected_indices;
    std::vector<std::int32_t> entry_indices;
    list->selected_indices(&selected_indices);
    auto const selected_count = selected_indices.size();
    if (selected_count != 0) {
        entry_indices.reserve(selected_count);
        for (std::size_t position = 0; position < selected_count; ++position) {
            auto entry = list_entry_at(selected_indices[position]);
            if (entry.get() != nullptr) {
                entry_indices.push_back(entry->entry_index);
            }
        }
        if (!entry_indices.empty()) {
            current_category->remove_entries(entry_indices);
            refresh_entries();
            update_control_states();
        }
    }
}

void MultiBrowserDialog::add_selected_entry_to_favorites() {
    if (current_category == nullptr) {
        return;
    }
    auto const selected_index = selected_list_index();
    if (selected_index == -1 || selected_index == -2) {
        return;
    }
    auto entry = list_entry_at(selected_index);
    if (entry.get() == nullptr || current_category == nullptr || current_category->entry_out_of_range(entry->entry_index)) {
        return;
    }
    MultiBrowserEntryDescription description;
    current_category->get_entry(entry->entry_index, description);
    add_favorite(description.path, description.is_folder);
    refresh_entries();
    update_control_states();
}

bool MultiBrowserDialog::handle_info_window_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed) || !source->has_identifier("gui.ok")) {
        return false;
    }
    auto* const info = info_window_slot().get();
    if (info != nullptr) {
        info->hide();
    }
    return true;
}

engine::gui::Window* MultiBrowserDialog::info_window() {
    auto& slot = info_window_slot();
    if (slot != nullptr) {
        return slot.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback{
        new engine::gui::ObjectEventCallbackMemberImpl<MultiBrowserDialog>(this, &MultiBrowserDialog::handle_info_window_event)};
    engine::FilePath const description_path("base:data/gui/descriptionwindow.xml");
    auto created = engine::gui::load_window_file(description_path, callback.get(), nullptr);
    if (slot.get() == created.get()) {
        created.reset();
    } else {
        if (slot != nullptr) {
            if (slot->shown && !slot->fading_out) {
                slot->hide();
            }
            slot.reset();
        }
        slot = std::move(created);
    }
    slot->set_reachable_under_modal(true);
    return slot.get();
}

void MultiBrowserDialog::show_selected_entry_info() {
    if (current_category == nullptr) {
        return;
    }
    auto const selected_index = selected_list_index();
    if (selected_index == -1 || selected_index == -2) {
        return;
    }
    auto entry = list_entry_at(selected_index);
    if (entry.get() == nullptr || current_category == nullptr || current_category->entry_out_of_range(entry->entry_index)) {
        return;
    }
    MultiBrowserEntryDescription description;
    current_category->get_entry(entry->entry_index, description);
    if (description.is_folder || preview_loader == nullptr) {
        return;
    }
    auto const previous_reads_text_only = bitmap_preview_loader()->reads_text_only;
    bitmap_preview_loader()->reads_text_only = true;
    engine::JobState job;
    engine::gui::PreviewInformation information;
    auto& job_content = job.content();
    job_content.errors_as_warnings = true;
    job_content.warnings_suppressed = true;
    auto const loaded = static_cast<engine::gui::PreviewLoader*>(preview_loader.get())->read_information(job, description.path, information);
    if (loaded) {
        auto* const dialog_window = info_window();
        if (dialog_window != nullptr) {
            std::string title = description.name;
            if (title.empty()) {
                engine::FilePath title_path;
                description.path.get_file_name(title_path.text);
                if (hide_extension) {
                    title_path.remove_extension();
                }
                title = title_path.text;
            }
            dialog_window->set_title(title);
            auto text_field = dialog_window->find_text_field_view("description.textfield");
            if (text_field.get() != nullptr) {
                text_field->set_string_value_checked(information.summary.c_str());
            }
            dialog_window->show();
            auto ok_button = dialog_window->find_button_view("gui.ok");
            if (ok_button.get() != nullptr) {
                ok_button->set_focused(true);
            }
        }
    }
    bitmap_preview_loader()->reads_text_only = previous_reads_text_only;
}

void MultiBrowserDialog::add_entry_with_file_chooser() {
    if (current_category != nullptr && current_category->can_add_entry()) {
        std::vector<engine::FilePath> chosen;
        auto flags = engine::gui::FileDialogFlag::open | engine::gui::FileDialogFlag::multiple_selection;
        if (preview_loader != nullptr && !bitmap_preview_loader()->keeps_alpha) {
            flags |= engine::gui::FileDialogFlag::opaque_preview;
        }
        engine::FilePath default_directory;
        auto const result = choose_files(&flags, "Select File", nullptr, default_path_identifier.c_str(), &default_directory, file_filter_text.c_str(), &chosen,
                                         preview_loader.get());
        if (result == engine::gui::DialogResult::accepted) {
            for (auto const& path : chosen) {
                current_category->add_entry(path);
            }
        }
    }
    apply_selected_paths_to_list();
    select_entry_for_selected_path();
    update_control_states();
}

void MultiBrowserDialog::select_entry_for_selected_path() {
    engine::FilePath path;
    if (!selected_paths.empty()) {
        path.assign(selected_paths.front());
    }
    if (!path.text.empty()) {
        auto const count = categories.size();
        ASSERT(count < std::size_t(INT32_MAX));
        if (count != 0) {
            std::int32_t found_index = -1;
            std::int32_t best_priority = -1;
            for (std::size_t index = 0; index < count; ++index) {
                auto* const category = categories[index].get();
                if (category->selection_priority <= best_priority && found_index != -1) {
                    continue;
                }
                if (category->can_open_path(path)) {
                    best_priority = category->selection_priority;
                    found_index = static_cast<std::int32_t>(index);
                }
            }
            if (found_index != -1) {
                current_category = categories[static_cast<std::size_t>(found_index)].get();
                current_category->set_path(path);
                current_category->refresh(false);
                refresh_entries();
                if (selected_paths.empty() && !path.text.empty()) {
                    selected_paths.emplace_back(path);
                }
                apply_selected_paths_to_list();
                return;
            }
        }
    }
    if (current_category != nullptr) {
        current_category->refresh(false);
    }
    refresh_entries();
    auto list = find_list_view("entry.list");
    if (list.get() != nullptr) {
        list->set_selected_index(-1, true);
    }
}

void MultiBrowserDialog::show_entry_menu() {
    if (current_category == nullptr) {
        return;
    }
    auto const selected_index = selected_list_index();
    if (selected_index == -1 || selected_index == -2) {
        return;
    }
    auto entry = list_entry_at(selected_index);
    if (entry.get() == nullptr) {
        return;
    }
    auto const can_remove = current_category != nullptr && current_category->can_remove();
    auto const can_add_to_favorites = current_category != nullptr && current_category->can_add_to_favorites();
    auto const is_file = !entry->is_folder;
    std::string remove_text;
    if (current_category != nullptr) {
        remove_text.assign(current_category->remove_label(true));
    } else {
        remove_text.assign("Remove");
    }
    engine::IntrusivePointer<engine::gui::MenuItemMenu> const menu{new engine::gui::MenuItemMenu()};
    auto const info_item = menu->add_text_item("Info");
    static_cast<engine::gui::GUIObject*>(info_item.item)->set_enabled(is_file);
    auto* const favorites = favorites_category();
    auto const already_favorite = favorites != nullptr && favorites->has_path(entry->path);
    auto const favorites_item = menu->add_text_item(already_favorite ? "Added to Favorites" : "Add to Favorites");
    static_cast<engine::gui::GUIObject*>(favorites_item.item)->set_enabled(can_add_to_favorites && !already_favorite);
    auto const reveal_item = menu->add_text_item("Open in Finder");
    static_cast<engine::gui::GUIObject*>(reveal_item.item)
        ->set_enabled(!entry->path.text.empty() && entry->path.text.front() == '/' && engine::File::path_exists(entry->path));
    menu->add_separator();
    auto const remove_item = menu->add_text_item(remove_text.c_str());
    static_cast<engine::gui::GUIObject*>(remove_item.item)->set_enabled(can_remove);
    menu->set_default_item(info_item.index);
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    auto const chosen = pop_up.show(0, nullptr);
    if (chosen != -1) {
        if (chosen == static_cast<std::int32_t>(info_item.index)) {
            show_selected_entry_info();
        } else if (chosen == static_cast<std::int32_t>(favorites_item.index)) {
            add_selected_entry_to_favorites();
        } else if (chosen == static_cast<std::int32_t>(reveal_item.index)) {
            auto folder = entry->path;
            if (!entry->is_folder) {
                folder.reduce_to_directory();
            }
            engine::System::shell_execute(folder, {});
        } else if (chosen == static_cast<std::int32_t>(remove_item.index)) {
            remove_selected_entries();
        }
    }
}

bool MultiBrowserDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    switch (static_cast<engine::gui::ViewEvent>(data->type)) {
    case engine::gui::ViewEvent::pressed:
        if (source->has_identifier("add.button")) {
            show_add_menu();
            return true;
        }
        if (source->has_identifier("info.button")) {
            show_selected_entry_info();
            return true;
        }
        if (source->has_identifier("back.button")) {
            go_back();
            return true;
        }
        if (source->has_identifier("forward.button")) {
            go_forward();
            return true;
        }
        if (source->has_identifier("typepath.button")) {
            show_file_path_field = !show_file_path_field;
            update_path_field_layout();
            return true;
        }
        if (source->has_identifier("up.button")) {
            go_up();
            return true;
        }
        if (source->has_identifier("showdetails.button")) {
            show_details = !show_details;
            modified = true;
            update_details_layout();
            return true;
        }
        if (source->has_identifier("searchpreferences.button")) {
            show_search_scope_menu();
            return true;
        }
        if (source->has_identifier("gui.ok") && !selected_paths.empty()) {
            request_close(engine::gui::DialogResult::accepted);
            return true;
        }
        return false;
    case engine::gui::ViewEvent::boolean_value_changed: {
        if (!source->has_identifier("hideextension.checkbox")) {
            return false;
        }
        auto const hides = data->argument != 0;
        if (hide_extension != hides) {
            modified = true;
            hide_extension = hides;
            refresh_entries();
        }
        return true;
    }
    case engine::gui::ViewEvent::numeric_value_changed: {
        if (!source->has_identifier("previewsize.slider")) {
            return false;
        }
        ASSERT(std::holds_alternative<double>(data->first));
        set_preview_size_fraction(static_cast<float>(std::get<double>(data->first)));
        return false;
    }
    case engine::gui::ViewEvent::selection_changed:
        if (source->has_identifier("category.list")) {
            select_category_index(data->argument);
            return true;
        }
        if (source->has_identifier("entry.list")) {
            collect_selected_paths();
            return true;
        }
        return false;
    case engine::gui::ViewEvent::item_double_clicked:
        if (!source->has_identifier("entry.list")) {
            return false;
        }
        activate_entry(data->argument);
        return true;
    case engine::gui::ViewEvent::item_secondary_clicked:
        if (!source->has_identifier("entry.list")) {
            return false;
        }
        show_entry_menu();
        return true;
    case engine::gui::ViewEvent::combo_selection_changed:
        if (!source->has_identifier("filetype.combobox")) {
            return false;
        }
        selected_file_filter = data->argument;
        refresh_entries();
        return true;
    case engine::gui::ViewEvent::edit_committed:
        if (source->has_identifier("path.textfield")) {
            if (!close_requested) {
                open_typed_path();
            }
            return true;
        }
        if (!source->has_identifier("search.textfield")) {
            return false;
        }
        if (!close_requested) {
            search_from_field();
        }
        return true;
    default:
        return false;
    }
}

void MultiBrowserDialog::set_preview_size_fraction(float fraction) {
    auto const clamped = std::fmin(fraction, 1.0f);
    auto const bounded = fraction > 0.0f ? clamped : 0.0f;
    auto const size = preview_size_for(bounded, true);
    if (size == preview_size) {
        return;
    }
    modified = true;
    preview_image_manager->flush();
    auto list = find_list_view("entry.list");
    auto keeps_scroll_position = false;
    float horizontal_ratio = 0.0f;
    float vertical_ratio = 0.0f;
    if (list.get() != nullptr) {
        engine::gui::Point scroll_position;
        auto const has_scroll_position = list->parent_scroll_position(&scroll_position);
        auto const width = list->rect.width;
        auto const height = list->rect.height;
        if (has_scroll_position && height >= 1 && width >= 1) {
            horizontal_ratio = static_cast<float>(scroll_position.x) / static_cast<float>(width);
            vertical_ratio = static_cast<float>(scroll_position.y) / static_cast<float>(height);
            keeps_scroll_position = true;
        }
    }
    preview_size_fraction = bounded;
    preview_size = size;
    folder_image_slot().reset();
    no_preview_image_slot().reset();
    refresh_entries();
    update_control_states();
    if (keeps_scroll_position && list.get() != nullptr) {
        engine::gui::Point target{
            .x = static_cast<std::int32_t>(horizontal_ratio * static_cast<float>(list->rect.width)),
            .y = static_cast<std::int32_t>(vertical_ratio * static_cast<float>(list->rect.height)),
        };
        list->scroll_parent_to(&target);
    }
}

void MultiBrowserDialog::update_controls() {
    close_requested = false;
    auto list = find_list_view("category.list");
    if (list.get() != nullptr) {
        auto const category_count = static_cast<std::int32_t>(categories.size());
        while (true) {
            auto const row_count = static_cast<std::int32_t>(list->items.size());
            if (row_count <= category_count) {
                break;
            }
            list->remove_item(row_count - 1, true);
        }
        list.reset();
    }
    if (shows_recent_folders) {
        std::size_t folder_category_index = 0;
        while (folder_category_index < categories.size() && !categories[folder_category_index]->has_file_system_type()) {
            ++folder_category_index;
        }
        if (folder_category_index != categories.size()) {
            std::vector<engine::FilePath> recent_folders;
            for (auto const& folder : engine::gui::recent_data().folders) {
                recent_folders.push_back(folder);
            }
            if (recent_folders.size() > RECENT_FOLDER_LIMIT) {
                recent_folders.erase(recent_folders.begin() + RECENT_FOLDER_LIMIT, recent_folders.end());
            }
            if (!recent_folders.empty()) {
                auto recent_list = find_list_view("category.list");
                if (recent_list.get() != nullptr) {
                    recent_list->add_separator(false);
                    for (auto const& folder : recent_folders) {
                        std::string name = folder.file_name();
                        if (name.size() >= RECENT_FOLDER_NAME_LIMIT) {
                            name.resize(RECENT_FOLDER_NAME_LENGTH, '\0');
                            name.append("...");
                        }
                        auto item = engine::gui::ListItem::create_with_text(&name);
                        engine::IntrusivePointer<RecentFolderUserObject> const user_object{new RecentFolderUserObject(folder)};
                        item->set_user_object(user_object.get());
                        auto icon = category_icon_image();
                        item->set_image(icon.get(), true);
                        icon.reset();
                        auto secondary_icon = category_icon_image();
                        item->set_selected_image(secondary_icon.get(), true);
                        secondary_icon.reset();
                        recent_list->add_item(std::move(item), false);
                    }
                    recent_list->layout();
                }
            }
        }
    }
    engine::gui::Dialog::update_controls();
}

void MultiBrowserDialog::set_preview_enabled(bool enabled) {
    auto* const loader = bitmap_preview_loader();
    if (loader == nullptr || loader->keeps_alpha == enabled) {
        return;
    }
    loader->keeps_alpha = enabled;
    refresh_entries();
    update_control_states();
}

void MultiBrowserDialog::set_file_filters(char const* file_filter) {
    if (file_filter != nullptr) {
        file_filter_text.assign(file_filter);
        engine::gui::FileFilter::parse(file_filter, file_filters);
    } else {
        file_filter_text.clear();
        file_filters.clear();
    }
    selected_file_filter = -1;
    auto combo = find_combo_box_view("filetype.combobox");
    if (combo.get() == nullptr) {
        return;
    }
    combo->clear_items(false);
    for (auto const& filter : file_filters) {
        combo->add_item(filter.description.c_str(), false);
    }
    auto select_index = selected_file_filter;
    if (!file_filters.empty()) {
        selected_file_filter = 0;
        select_index = 0;
    }
    combo->select_item(select_index, false);
    combo->refresh_items();
}

void MultiBrowserDialog::layout_category_list() {
    auto list = find_list_view("category.list");
    auto scroll = find_scroll_view("category.scroll");
    auto splitter = find_splitter_view("splitter");
    if (list.get() == nullptr || scroll.get() == nullptr || splitter.get() == nullptr) {
        return;
    }
    auto const preferred = list->preferred_size;
    if (preferred.height > scroll->rect.height) {
        return;
    }
    splitter->set_pane_size(0, &preferred);
}

engine::gui::DialogResult MultiBrowserDialog::run(std::vector<engine::FilePath>* selected, bool multiple) {
    preview_image_manager->set_active(true);
    if (!default_path_identifier.empty()) {
        for (auto const& owned_category : categories) {
            auto* const category = owned_category.get();
            if (category == nullptr) {
                continue;
            }
            auto* const file_system_category = dynamic_cast<MultiBrowserFileSystemCategory*>(category);
            if (file_system_category == nullptr || file_system_category->shows_root || file_system_category->resets_to_root) {
                continue;
            }
            engine::FilePath directory;
            if (engine::gui::GuiDefaultPaths::instance().get_default_path(default_path_identifier.c_str(), directory)) {
                file_system_category->listing.set_path_or_current_directory(directory);
                file_system_category->root.assign(directory);
            }
        }
    }
    multiple_selection = multiple;
    if (&selected_paths != selected) {
        selected_paths.assign(selected->begin(), selected->end());
    }
    layout_category_list();
    select_entry_for_selected_path();
    update_control_states();
    auto const result = run_modal();
    auto* const info = info_window_slot().get();
    if (info != nullptr && info->shown && !info->fading_out) {
        info->hide();
    }
    if (result == engine::gui::DialogResult::accepted) {
        if (&selected_paths != selected) {
            selected->assign(selected_paths.begin(), selected_paths.end());
        }
        for (auto path = selected_paths.rbegin(); path != selected_paths.rend(); ++path) {
            add_recent_path(*path);
        }
    } else {
        selected->clear();
    }
    remember_category_directories();
    preview_image_manager->set_active(false);
    return result;
}

namespace {
constexpr std::int32_t home_category_type = 2;
}

void MultiBrowserDialog::add_home_category(std::int32_t priority) {
    auto home = create_file_system_category("Home", default_browser_directory(), true, true, true);
    home->type = home_category_type;
    home->set_searchable(1.1f, true);
    add_category(std::move(home), priority, false);
}

namespace {
constexpr std::int32_t file_system_priority = 1;

constexpr std::int32_t home_priority = 3;

constexpr std::int32_t no_priority = 0;
}

void MultiBrowserDialog::add_file_system_and_recent_categories() {
    {
        engine::FilePath root;
        add_file_system_category(file_system_priority, false, "File System", root, file_system_category_type);
    }
    add_recent_category(no_priority, false);
    add_favorites_category(no_priority, false);
    add_home_category(home_priority);
}

void MultiBrowserDialog::select_park_base() {
    auto const base = park_file_path();
    set_base_category("Park Base", base, false);
}
}
