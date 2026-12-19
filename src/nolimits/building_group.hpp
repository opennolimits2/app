#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster_style.hpp"

#include <vector>

namespace nolimits {
struct BuildingGroup {
    std::vector<NLSection*> sections;
    bool all_start_track = false;
    bool all_end_track = false;
    bool storage_before = false;
    bool storage_after = false;
    double average_length = 0;

    void analyze();
    void frame_at(engine::Matrix4x3rm<float>* frame, double distance, double section_position) const;
};
}
