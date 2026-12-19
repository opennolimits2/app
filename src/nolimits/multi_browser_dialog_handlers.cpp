#include "engine/file_path.hpp"
#include "engine/gui/abstract_preview_image_manager.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/job_state.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_list_entry.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
namespace {
engine::IntrusivePointer<engine::RefObject> retained_user_object(engine::gui::ListItem const& item) {
    return engine::IntrusivePointer<engine::RefObject>::retained(item.user_object.get());
}

}

template <typename PathSource>
engine::IntrusivePointer<engine::RefObject> MultiBrowserDialog::cached_image(engine::IntrusivePointer<engine::RefObject>& slot, std::int32_t size,
                                                                          PathSource&& path_source) {
    if (slot == nullptr) {
        auto const path = path_source();
        slot.reset(preview_image_manager->load(size, size, path, icon_loader.get()).release_ownership());
    }
    return slot;
}

engine::IntrusivePointer<engine::RefObject> MultiBrowserDialog::preview_image(engine::FilePath const* path) {
    if (preview_loader != nullptr) {
        auto loaded = preview_image_manager->load(preview_size, preview_size, *path, preview_loader.get());
        return engine::IntrusivePointer<engine::RefObject>{loaded.release_ownership()};
    }
    return cached_image(no_preview_image_slot(), preview_size,
                        [] { return engine::gui::BitmapPreviewLoader::no_preview_image_path(); });
}

engine::IntrusivePointer<engine::RefObject> MultiBrowserDialog::folder_preview_image() {
    return cached_image(folder_image_slot(), preview_size, [] { return engine::FilePath("base:data/icons/Folder.png"); });
}

engine::IntrusivePointer<engine::RefObject> MultiBrowserDialog::category_icon_image() {
    return cached_image(category_image_slot(), scaled_spacing,
                        [] { return engine::FilePath("base:data/icons/Folder.png"); });
}

void MultiBrowserDialog::collect_selected_paths() {
    selected_paths.clear();
    auto list = find_list_view("entry.list");
    if (list.get() != nullptr) {
        auto const count = static_cast<std::int32_t>(list->items.size());
        for (std::int32_t index = 0; index < count; ++index) {
            auto item = list->item(index);
            if (item->selected == 0) {
                continue;
            }
            auto user_object = retained_user_object(*item);
            if (user_object.get() == nullptr) {
                continue;
            }
            auto* const entry = as_list_entry(user_object.get());
            if (entry != nullptr && !entry->is_folder) {
                selected_paths.emplace_back(entry->path);
            }
        }
    }
    update_control_states();
}

void MultiBrowserDialog::apply_selected_paths_to_list() {
    auto list = find_list_view("entry.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const count = static_cast<std::int32_t>(list->items.size());
    std::int32_t selected_position = -1;
    for (std::int32_t index = 0; index < count; ++index) {
        auto item = list->item(index);
        auto user_object = retained_user_object(*item);
        if (user_object.get() != nullptr) {
            auto* const entry = as_list_entry(user_object.get());
            if (entry != nullptr && !entry->is_folder && !selected_paths.empty()) {
                if (entry->path.text == selected_paths.front().text && selected_position == -1) {
                    selected_position = index;
                }
            }
        }
        item->selected = selected_position == index;
    }
    if (selected_position != -1) {
        list->scroll_item_visible(selected_position);
    }
    list->layout();
}

void MultiBrowserDialog::activate_entry(std::int32_t index) {
    if (current_category == nullptr) {
        return;
    }
    auto list = find_list_view("entry.list");
    if (index < 0 || list.get() == nullptr || static_cast<std::int32_t>(list->items.size()) <= index) {
        return;
    }
    auto item = list->item(index);
    auto user_object = retained_user_object(*item);
    if (user_object.get() == nullptr) {
        return;
    }
    auto* const entry = as_list_entry(user_object.get());
    if (entry == nullptr) {
        return;
    }
    if (entry->is_folder) {
        current_category->open_entry(entry->entry_index);
        record_location();
        refresh_entries();
        update_control_states();
        return;
    }
    selected_paths.clear();
    selected_paths.emplace_back(entry->path);
    request_close(engine::gui::DialogResult::accepted);
}

void MultiBrowserDialog::paint_entry_link_arrow(engine::gui::Graphics* graphics, engine::gui::ListItem const& item) {
    auto* const category = current_category;
    if (category == nullptr) {
        return;
    }
    auto const& rect = item.rect;
    auto user_object = retained_user_object(item);
    if (user_object.get() == nullptr) {
        return;
    }
    auto* const entry = as_list_entry(user_object.get());
    if (entry == nullptr) {
        return;
    }
    MultiBrowserEntryDescription description;
    if (category->entry_out_of_range(entry->entry_index)) {
        return;
    }
    category->get_entry(entry->entry_index, description);
    if (!description.user_entry) {
        return;
    }
    auto arrow = engine::gui::skin()->bitmap("linkArrowBitmap");
    if (arrow.get() == nullptr) {
        return;
    }
    auto const arrow_height = static_cast<float>(arrow->size.height);
    auto const item_height = static_cast<float>(rect.height) * 0.4f;
    if (!(item_height > arrow_height)) {
        return;
    }
    auto const scale = engine::gui::scale();
    auto const previous_blend_mode = graphics->set_blend_mode(engine::gui::BlendMode::alpha_blend);
    auto const offset_y = static_cast<std::int32_t>(scale * static_cast<float>(-5));
    auto const offset_x = static_cast<std::int32_t>(scale * static_cast<float>(3));
    graphics->draw_bitmap(rect.x + offset_x, rect.y + offset_y + rect.height - arrow->size.height, arrow.get());
    graphics->set_blend_mode(previous_blend_mode);
}
}
