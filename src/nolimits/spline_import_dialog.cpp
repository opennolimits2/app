#include "nolimits/spline_import_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <cstddef>
#include <cstdint>
#include <new>

namespace nolimits {

SplineImportDialog::SplineImportDialog() : distance(2.0) {
    engine::FilePath const layout_path("base:data/gui/editor/professional/splineimport.xml");
    load_path(layout_path, true);
}

void SplineImportDialog::exchange_data(engine::gui::DataExchange* exchange) {
    auto* const units = unit_system().get();
    exchange->converted_double("distance.textfield", &distance, units->distance_converter());
    exchange->validate_number_range_effect("distance.textfield", 0.1, 15.0, units->distance_converter());
    exchange->set_label_text("distanceunit.label", units->length_unit_name());
    auto spline_choice = static_cast<std::int32_t>(spline_type);
    exchange->integer("splinetype.radiogroup", &spline_choice);
    spline_type = static_cast<SplineImportType>(spline_choice);
}

}
