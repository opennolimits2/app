#pragma once

#include "engine/matrix.hpp"
#include "engine/quaternion.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/trace.hpp"
#include "nolimits/track_end_extents.hpp"
#include "nolimits/track_handle.hpp"
#include "nolimits/track_interval.hpp"
#include "nolimits/track_segmentation.hpp"
#include "engine/vector.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <typeinfo>
#include <vector>

namespace engine {
struct GameObject;
struct Entity;
struct JobState;
}

namespace nolimits {
struct NLCoaster;
struct CustomTrack;
struct BranchTrack;
struct NLTrackTrigger;
struct TrackPoint;
struct RollPoint;
struct NL4DParameterPoint;
struct TrackTriggerPoint;
struct SupportTrackPoint;

struct TrackPoint;

struct NLSpecialTrack;
struct EditObject;

enum class BranchLink {
    none,
    transfer,
    switched,
};

struct BranchHostedObject {
    engine::IntrusivePointer<engine::GameObject> scene_object;
    engine::IntrusivePointer<engine::GameObject> object;
    engine::Matrix4x3rm<float> frame;
};

struct NLCoaster;
struct NLVertex;
struct CustomTrackPickObject;
struct TrackEndConnection;
struct TrackLodSet;
struct PathTable;

}
