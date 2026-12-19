#pragma once

#include "nolimits/editor.hpp"

#include <cstdint>

namespace nolimits {

enum class TrackExportTable;

void import_track_spline(Park* park, NLCoaster* coaster);
void export_track_data(Park* park, NLCoaster* coaster, TrackExportTable export_table);
void export_scenery(Park* park);
void export_supports(Park* park, NLCoaster* coaster);
void import_terrain(Park* park, Editor* editor);
void export_terrain(Park* park);

}
