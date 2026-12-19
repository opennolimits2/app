#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/prefab_support_component.hpp"
#include "nolimits/rail_connector_placement_type.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace engine {

struct JobState;

}

namespace nolimits {

struct FinalRenderCreateRascInput;
struct BaseTrack;
struct NLCoaster;
struct CustomTrack;
struct SupportTrackPoint;
struct PrefabNodeData;

using RailConnectorShapeCallback = std::function<void(engine::JobState&, FinalRenderCreateRascInput&)>;

struct RailConnectorPlacement {
    RailConnectorShapeCallback shape_callback;
    engine::Matrix4x3rm<double> track_frame;
    engine::Matrix4x3rm<double> connector_frame;
    double step_coord = 0;
    engine::Vector3<double> position;
    double tie_intersection_length = 0;
    double brake_and_transport_intersection_length = 0;
    double catwalk_intersection_length = 0;
    std::int32_t track_index = 0;
    RailConnectorPlacementType placement_type = RailConnectorPlacementType::none;
    bool inverted = false;
    bool band_m_style = false;
    bool band_m_dive_style = false;

    RailConnectorShapeCallback& callback();
    void reset();
};

struct SupportRailConnector : Support, SelectableSupportComponent, ColorableSupportComponent, PrefabSupportComponent {
    SupportRailConnector(PrefabNodeData const* data, std::uint32_t properties, std::uint32_t color, bool dims_tunnel);
    ~SupportRailConnector() override;
    SelectableSupportComponent const* query_selectable_component() const override;
    ColorableSupportComponent const* query_colorable_component() const override;
    SupportRailConnector const* query_as_rail_connector() const override;
    Support const* as_support() const override;

    engine::FilePath& path();
    engine::FilePath const& path() const;
    void refresh();
    void update_placement(NLCoaster const* coaster, engine::Matrix4x3rm<double> const* frame, BaseTrack* base_track, double const* step_coord);
    void set_size(double new_size);
    void set_kind(std::uint32_t new_kind);
    void set_owner_point(SupportTrackPoint* point);
    SupportRailNode* support_node(std::int32_t index, bool used_only);
    std::int32_t support_node_index(SupportRailNode const* node, bool used_only) const;
    double track_frame_heading(double pitch_limit) const;
    double connector_frame_heading() const;
    engine::Matrix4x3rm<double> const* placement_track_frame() const;

    std::int32_t used_support_node_count = 0;
    std::array<SupportRailNode, 6> support_nodes;
    SupportTrackPoint* owner_point = nullptr;
    CustomTrack const* owner_track = nullptr;
    double track_position = 0;
    RailConnectorPlacement placement;
    std::array<double, 3> parameters = {};
    double size = 0;
    engine::FilePath path_value;
    std::int32_t kind = 0;
    void place_frame_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position, RailConnectorPlacementType type);
    void place_pair_with_callback(engine::Matrix4x3rm<double> const& frame, RailConnectorPlacementType type);
    void place_horizontal_frame_node(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position, RailConnectorPlacementType type,
                                     bool tube_spine);
    void place_crossbar_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position, bool second_type, bool tube_spine);
    void place_triple_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position);
    void place_double_frame_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position, RailConnectorPlacementType type);
    void place_pair_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position);
    void place_rail_end_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position, RailConnectorPlacementType type);
};


}
