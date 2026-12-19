#include "nolimits/support_rail_connector.hpp"

#include "nolimits/park_read_chunks.hpp"

namespace nolimits {
RailConnectorShapeCallback& RailConnectorPlacement::callback() {
    return shape_callback;
}

void RailConnectorPlacement::reset() {
    track_frame = engine::Matrix4x3rm<double>::identity();
    connector_frame = engine::Matrix4x3rm<double>::identity();
    step_coord = 0;
    position = {};
    tie_intersection_length = 0;
    brake_and_transport_intersection_length = 0;
    catwalk_intersection_length = 0;
    track_index = -1;
    placement_type = RailConnectorPlacementType::none;
    inverted = false;
    band_m_style = false;
    band_m_dive_style = false;
    RailConnectorShapeCallback empty;
    callback().swap(empty);
}
}
