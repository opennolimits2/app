#include "nolimits/terrain_from_scenery_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"

#include <new>

namespace nolimits {

TerrainFromSceneryDialog::TerrainFromSceneryDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/professional/terrainfromscenery.xml");
    load_path(layout_path, true);
}

void TerrainFromSceneryDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->integer("scandirection.radiogroup", &scan_direction);
}

}
