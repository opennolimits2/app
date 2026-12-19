#include "nolimits/import_coaster_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/main.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

namespace nolimits {

namespace {

constexpr std::int32_t NO_SELECTION = -1;

}

ImportCoasterDialog::ImportCoasterDialog() {
    engine::FilePath const path("base:data/gui/editor/coaster/importcoasterdialog.xml");
    load_path(path, true);
}

ImportCoasterDialog::~ImportCoasterDialog() = default;

void ImportCoasterDialog::update_controls() {
    auto list = find_list_view("coaster.list");
    if (list.get() != nullptr) {
        list->clear_items(false);
        auto const count = entries.size();
        if (count != 0) {
            for (std::size_t position = 0; position != count; ++position) {
                list->add_text_item(entries[position].name.c_str(), false);
            }
        }
        auto const selected = selected_index;
        if (selected >= 0 && count > static_cast<std::uint32_t>(selected)) {
            list->set_selected_index(selected, false);
        }
        list->layout();
    }
    set_view_enabled("gui.ok", selected_index != NO_SELECTION);
    Dialog::update_controls();
}

void ImportCoasterDialog::exchange_data(engine::gui::DataExchange* exchange) {
    if (exchange->direction != engine::gui::DataExchangeDirection::from_controls) {
        return;
    }
    auto list = find_list_view("coaster.list");
    if (list.get() == nullptr) {
        return;
    }
    selected_index = list->selected_index();
}

bool ImportCoasterDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::selection_changed)) {
        return false;
    }
    if (!source->has_identifier("coaster.list")) {
        return false;
    }
    {
        auto list = find_list_view("coaster.list");
        if (list.get() != nullptr) {
            selected_index = list->selected_index();
        }
    }
    set_view_enabled("gui.ok", selected_index != NO_SELECTION);
    return false;
}

}
