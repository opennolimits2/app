#pragma once

#include "engine/gui/gui_dialog.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::gui {
struct DataExchange;
}

namespace nolimits {
enum class TerrainScanDirection {
    object_top,
    object_bottom,
};

struct TerrainFromSceneryDialog : engine::gui::Dialog {
    TerrainFromSceneryDialog();

    void exchange_data(engine::gui::DataExchange* exchange) override;

    std::int32_t scan_direction = 0;
};

}
