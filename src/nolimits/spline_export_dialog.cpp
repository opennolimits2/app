#include "nolimits/spline_export_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {

SplineExportDialog::SplineExportDialog(TrackExportTable export_type_choice)
    : distance(0.5),
      spline_type(export_type_choice == TrackExportTable::spline ? SplineExportType::editor_spline : SplineExportType::center_of_rails),
      tracks(SplineExportTracks::longest),
      export_type(export_type_choice) {
    engine::FilePath const layout_path("base:data/gui/editor/professional/splineexport.xml");
    load_path(layout_path, true);
}

void SplineExportDialog::update_controls() {
    auto* const window = this;
    Dialog::update_controls();
    auto const* title = "Spline Export Options";
    if (export_type == TrackExportTable::section) {
        title = "Section Export Options";
    }
    if (export_type == TrackExportTable::speed) {
        title = "Speed Export Options";
    }
    window->set_title_text(title);
    window->set_view_visible("distance.textfield", export_type != TrackExportTable::section);
    window->set_view_visible("distance.label", export_type != TrackExportTable::section);
    window->set_view_visible("distanceunit.label", export_type != TrackExportTable::section);
}

void SplineExportDialog::exchange_data(engine::gui::DataExchange* exchange) {
    if (export_type != TrackExportTable::section) {
        auto* const units = unit_system().get();
        exchange->converted_double("distance.textfield", &distance, units->distance_converter());
        exchange->validate_number_range_effect("distance.textfield", 0.001, 15.0, units->distance_converter());
        exchange->set_label_text("distanceunit.label", units->length_unit_name());
    }
    auto spline_choice = static_cast<std::int32_t>(spline_type);
    exchange->integer("splinetype.radiogroup", &spline_choice);
    spline_type = static_cast<SplineExportType>(spline_choice);
    auto tracks_choice = static_cast<std::int32_t>(tracks);
    exchange->integer("tracks.radiogroup", &tracks_choice);
    tracks = static_cast<SplineExportTracks>(tracks_choice);
}

}
