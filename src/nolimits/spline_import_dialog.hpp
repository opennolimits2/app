#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
enum class SplineImportType {
    editor_spline,
    center_of_rails,
};

struct SplineImportDialog : engine::gui::Dialog {
    SplineImportDialog();

    void exchange_data(engine::gui::DataExchange* exchange) override;

    double distance;
    SplineImportType spline_type = SplineImportType::editor_spline;
};
}
