#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/section.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/support.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct Support;
struct RollPoint;
struct NL4DParameterPoint;
struct TrackTriggerPoint;
struct SupportTrackPoint;
struct SegmentSeparatorPoint;
struct SectionSeparatorPoint;
struct SupportRailConnector;

struct BaseTrack;
struct CustomTrack;

struct TrackPoint : SinglePickIndexPickObject {
    TrackPoint(double vertex_span_position, bool uses_first_trace);
    engine::IntrusivePointer<engine::RefObject> create_pick_memento(std::uint64_t index, std::uint64_t argument) override;
    bool restore_pick_memento(engine::RefObject* memento) override;
    bool modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) override;
    bool supports_move_type(PickMoveType type, std::uint64_t index) const override;
    engine::Vector3<float> pick_position(std::uint64_t index) const override;
    TrackPoint* as_track_point() override;
    virtual SupportTrackPoint* as_support_track_point();
    SupportRailConnector* support_rail_connector();
    void description_text(std::string* description) const;
    virtual RollPoint* as_roll_point();
    virtual NL4DParameterPoint* as_four_dimensional_parameter_point();
    virtual TrackTriggerPoint* as_track_trigger_point();
    virtual SegmentSeparatorPoint* as_separator_point();
    virtual SectionSeparatorPoint* as_section_separator_point();
    virtual void update_rail_connector(engine::Matrix4x3rm<double> const* frame, BaseTrack* base_track, double const* step_coord);

    void set_vertex_span_position(double position);
    void update_placement();
    double vertex_span_position_on_track(CustomTrack const* track);

    double vertex_span_position = 0;
    BaseTrack* base_track = nullptr;
    engine::Vector3<double> position = {};
    bool uses_first_trace = false;
    bool ignored = false;
    void frame_and_step_coord(engine::Matrix4x3rm<double>* frame, double* step_coord) const;
    bool move_along_trace(TrackTrace trace_index, engine::Vector3<double> const* moved_position, engine::Vector3<double> const* delta);
};

void const* track_point_interface_identifier();

struct FourDimensionalKey {
    double arc_length = 0;
    double parameter = 0;
};
}
