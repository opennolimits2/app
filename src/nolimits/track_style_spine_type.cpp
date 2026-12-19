#include "nolimits/track_style.hpp"

#include "engine/file_path.hpp"

namespace nolimits {
void TrackStyleSpineType::reset() {
    name.text.clear();
    kind = RailConnectorPlacementType::single_node;
    scale = DEFAULT_SPINE_TYPE_SCALE;
    weight = 1.0f;
    weight_scales_with_segment = true;
    allows_support_cross_ties = true;
}
}
