#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
enum class SplineExportType {
    editor_spline,
    center_of_rails,
};

enum class TrackExportTable {
    spline,
    speed,
    section,
};

enum class SplineExportTracks {
    longest,
    all,
};

struct SplineExportDialog : engine::gui::Dialog {
    explicit SplineExportDialog(TrackExportTable export_type_choice);

    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    double distance;
    SplineExportType spline_type;
    SplineExportTracks tracks;
    TrackExportTable export_type;
};

}
