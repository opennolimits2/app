#include "nolimits/set_terrain_height_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <new>

namespace nolimits {

SetTerrainHeightDialog::SetTerrainHeightDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/terrain/setheightwindow.xml");
    load_path(layout_path, true);
}

void SetTerrainHeightDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->converted_float("height.textfield", &height, unit_system().get()->distance_converter());
    exchange->set_label_text("unit.label", unit_system().get()->length_unit_name());
}

bool SetTerrainHeightDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto const pressed = source->has_identifier("setdefault.button");
    if (pressed) {
        set_view_numeric("height.textfield", unit_system().get()->length_to_unit(1.0));
    }
    return pressed;
}

}
