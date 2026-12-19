#include "nolimits/save_package_additional_files_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/multi_browser.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {

void SavePackageAdditionalFilesDialog::fill_list(engine::gui::ListView* list, std::vector<engine::FilePath> const& files, std::string& item_text) const {
    list->clear_items(false);
    for (auto const& file : files) {
        {
            engine::FilePath relative;
            base_path.relative_path_via_original(file, relative);
            relative.get_text(item_text);
        }
        list->add_text_item(item_text.c_str(), false);
    }
    list->layout();
}

bool SavePackageAdditionalFilesDialog::contains_path(std::vector<engine::FilePath> const& files, engine::FilePath const& path) {
    return std::any_of(files.begin(), files.end(), [&path](engine::FilePath const& known) { return known.text == path.text; });
}

SavePackageAdditionalFilesDialog::SavePackageAdditionalFilesDialog(engine::FilePath const& base) : base_path(base) {
    engine::FilePath const layout_path("base:data/gui/editor/file/filepackageaddfilewindow.xml");
    load_path(layout_path, true);
}

SavePackageAdditionalFilesDialog::~SavePackageAdditionalFilesDialog() = default;

void SavePackageAdditionalFilesDialog::exchange_data(engine::gui::DataExchange* exchange) {
    if (exchange->direction != engine::gui::DataExchangeDirection::to_controls) {
        return;
    }
    std::string text;
    auto* const window = this;
    auto list = window->find_list_view("detected.listview");
    if (list.get() != nullptr) {
        fill_list(list.get(), detected_files, text);
    }
    list = window->find_list_view("additional.listview");
    if (list.get() != nullptr) {
        fill_list(list.get(), chosen_files, text);
    }
}

bool SavePackageAdditionalFilesDialog::handle_pressed(engine::gui::GUIObject* source) {
    ChosenFiles chosen;
    if (source->has_identifier("add")) {
        engine::gui::DialogResult answer;
        {
            engine::FilePath directory;
            auto const flags = engine::gui::FileDialogFlag::open | engine::gui::FileDialogFlag::multiple_selection;
            answer = choose_files(&flags, "Select Additional Files", nullptr, "nolimits::browseadditionalfiles", &directory, nullptr, &chosen.files, nullptr);
        }
        if (answer != engine::gui::DialogResult::accepted) {
            return true;
        }
        auto changed = false;
        for (auto const& path : chosen.files) {
            if (contains_path(detected_files, path) || contains_path(chosen_files, path)) {
                continue;
            }
            chosen_files.emplace_back(path);
            changed = true;
        }
        if (changed) {
            transfer_data(false, nullptr);
        }
        return true;
    }
    if (!source->has_identifier("remove")) {
        return false;
    }
    auto list = find_list_view("additional.listview");
    if (list.get() != nullptr) {
        auto const count = static_cast<std::int32_t>(list->items.size());
        auto changed = false;
        for (auto index = count - 1; index >= 0; --index) {
            auto item = list->item(index);
            if (item->selected != 0 && chosen_files.size() > static_cast<std::size_t>(index)) {
                chosen_files.erase(chosen_files.begin() + index);
                list->remove_item(index, false);
                changed = true;
            }
        }
        if (changed) {
            list->layout();
            transfer_data(false, nullptr);
        }
    }
    update_remove_button();
    return true;
}

void SavePackageAdditionalFilesDialog::update_remove_button() {
    auto list = find_list_view("additional.listview");
    if (list.get() == nullptr) {
        return;
    }
    auto button = find_button_view("remove");
    if (button.get() == nullptr) {
        return;
    }
    auto const enabled = list->selected_index() != -1;
    button->set_enabled(enabled);
}

bool SavePackageAdditionalFilesDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::selection_changed)) {
        return false;
    }
    if (!source->has_identifier("additional.listview")) {
        return false;
    }
    update_remove_button();
    return true;
}

void SavePackageAdditionalFilesDialog::update_controls() {
    Dialog::update_controls();
    update_remove_button();
}

}
