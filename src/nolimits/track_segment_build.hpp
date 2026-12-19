#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/bolt_instance.hpp"
#include "nolimits/track_slot_build.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace engine {
struct GameObject;
struct JobState;
}

namespace nolimits {
struct CoasterStyleSettings;
struct GameObjectRegistrationTarget;
struct NLCoaster;
struct Device;
struct TrackAttachmentRecord;
struct PathTable;
struct Segment;
struct Track;

struct BoltPlacementOptions {
    float size_override = 0;
    bool inverts_nut = false;
    bool second_variant = false;
    bool uses_size_override = false;
};

struct SegmentDeviceExtents {
    double brake_start_end_gap = 0;
    double transport_start_end_gap = 0;
    double gap = 0;
    double brake_rasc_intersect_gap = 0;
    double brake_rasc_intersect_offset = 0;
    double transport_rasc_intersect_gap = 0;
    double transport_rasc_intersect_offset = 0;
    bool has_brake = false;
    bool has_transport = false;
    bool sub_segmentation = false;
};




struct PlacementSearch {
    double start = 0;
    double end = 0;
    std::vector<std::pair<double, double>> blocked;

    std::vector<std::pair<double, double>> collect_free_intervals() const;
};

}
