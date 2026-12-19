#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/beam_node_type.hpp"
#include "nolimits/beam_profile.hpp"
#include "nolimits/pick_memento.hpp"
#include "nolimits/scene_object_memento.hpp"
#include "nolimits/support_footer.hpp"

#include <cstdint>

namespace nolimits {
template <typename Payload>
struct PickMemento : NLPickMemento {
    Payload payload;

    using NLPickMemento::NLPickMemento;
};

struct FreeNodeMementoPayload {
    engine::Vector3<float> position;
    std::int32_t flags = 0;
};

struct FooterNodeMementoPayload {
    engine::Vector3<float> position;
    float rotation = 0;
    float height_offset = 0;
    std::int32_t flags = 0;
    FooterType footer_type = FooterType::steel_box;
    FooterConnectionStyle connection_style = FooterConnectionStyle::simple;
    std::int32_t color_index = 0;
};

struct BeamMementoPayload {
    engine::Vector2<float> size;
    float roll = 0;
    engine::Vector2<float> offset;
    float start_height_offset = 0;
    float end_height_offset = 0;
    float start_extension = 0;
    float end_extension = 0;
    std::int32_t flags = 0;
    std::int32_t color_index = 0;
    BeamType type = BeamType::none;
};

struct BeamNodeMementoPayload {
    float relative_position = 0;
    std::int32_t flags = 0;
    BeamNodeType node_type = BeamNodeType::standard_node;
};

struct TrackPointMementoPayload {
    double vertex_span_position = 0;
    engine::Vector3<double> position;
    double roll_angle_in_degrees = 0;
    bool roll_vertical = false;
    bool roll_strict = false;
    bool ignored = false;
};

struct VertexMementoPayload {
    engine::Vector3<double> position;
    double weight = 0;
    bool locked = false;
    bool strict = false;
};

struct SpecialTrackMementoPayload {
    engine::Vector3<double> position;
    engine::Vector3<double> rotation;
    engine::Matrix4x3rm<double> frame;
    bool locked = false;
};

using FreeNodePickMemento = PickMemento<FreeNodeMementoPayload>;
using FooterNodePickMemento = PickMemento<FooterNodeMementoPayload>;
using BeamPickMemento = PickMemento<BeamMementoPayload>;
using BeamNodePickMemento = PickMemento<BeamNodeMementoPayload>;
using TrackPointPickMemento = PickMemento<TrackPointMementoPayload>;
using SpecialTrackPickMemento = PickMemento<SpecialTrackMementoPayload>;
using VertexPickMemento = PickMemento<VertexMementoPayload>;
}
