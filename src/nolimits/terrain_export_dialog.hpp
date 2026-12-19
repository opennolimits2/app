#pragma once

#include "engine/gui/gui_dialog.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct DataExchange;
}

namespace nolimits {
enum class TerrainExportFormat {
    xml,
    collada,
    gltf,
    obj,
};

struct TerrainExportFormatChoice {
    std::string text;
    TerrainExportFormat value;
    bool initial;
};

struct TerrainExportFormatMapping {
    TerrainExportFormat format;
    TerrainExportFormat choice_value;
};

struct TerrainExportDialog : engine::gui::Dialog {
    TerrainExportDialog();

    void exchange_data(engine::gui::DataExchange* exchange) override;

    TerrainExportFormat format = TerrainExportFormat::xml;
    std::vector<TerrainExportFormatChoice> format_choices;
    std::vector<TerrainExportFormatMapping> format_mappings;
};

}
