#pragma once

#include "engine/base_object.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
struct SwitchTrackSpecialTrack;
struct BoxSpineSettings;

struct BandMTrackStyle : TrackStyle {
    struct CrossTieParams : engine::BaseObject {
        bool previous_lowered = false;
        bool current_lowered = false;
        bool next_lowered = false;
        bool lift = false;
        bool lift_every_step = false;
        bool chain_lift = false;
        std::uint8_t current_kind = 0;
        std::uint8_t previous_kind = 0;
        std::uint8_t next_kind = 0;
    };

    struct SpineCenterOffset {
        double offset = 0;
        bool fixed = false;
    };

    static constexpr std::int32_t STANDARD_BOX_SLOT = 0;
    static constexpr std::int32_t MEDIUM_BOX_SLOT = 1;
    static constexpr std::int32_t LARGE_BOX_SLOT = 2;
    static constexpr std::int32_t DEFAULT_SLOT = 3;
    static constexpr std::int32_t CHAIN_LIFT_SLOT = 4;
    static constexpr std::int32_t WING_CHAIN_LIFT_SLOT = 5;

    std::array<engine::Vector2<float>, 3> rail_points;

    engine::Vector2<float> const* rail_position(std::uint32_t index, std::int32_t slot) const override;
    engine::Vector3<double> center_offset_at(CenterOffsetRequest const& request) const override;
    engine::Vector3<double> center_offset(Segment const* segment, std::int32_t slot) const override;
    void build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                              double piece_length, double piece_start, double piece_end, double accumulated_length) const override;
    void add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const override;
    void build_tie_step(TrackMeshContext const* context) const override;
    std::int32_t plain_track_slot(Segment const* segment, std::int32_t requested) const override;
    void copy_mode_value(CoasterStyleSettings* settings, Segment const* segment, bool exact_modes_only) const override;
    void add_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                            BoxSpineSettings* settings, double piece_length, double piece_start, double piece_end, double, float radius,
                            float track_width, float segment_spacing, bool odd_step_ties) const;
    std::shared_ptr<engine::Texture> pattern_texture(CoasterStyleSettings const* settings, std::int32_t enabled) const override;
    std::int32_t has_feature(std::int32_t kind, Segment const* segment) const override;
    bool tube_spine(Segment const* segment) const;
    void build_first_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_first_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    virtual void build_cross_ties(TrackMeshContext const* context, bool at_start, bool at_end, bool skips_start_bolts, bool skips_end_bolts,
                                  bool lowered, bool lift, bool lift_every_step, bool odd_step, CrossTieParams const* options) const;
    virtual SpineCenterOffset spine_center_offset(std::int32_t slot) const;

    BandMTrackStyle(TrackStyleId track_style_id);
    void rotate_when_inverted(ModuleEntry& entry) const;

private:
    struct EndShape {
        bool swing = false;
        bool shift = false;
        bool secondary_present = false;
    };

    static std::uint8_t current_kind(std::int32_t slot, bool mirrored);
    static std::uint8_t neighbor_kind(std::int32_t slot, bool mirrored);
    static std::uint8_t override_kind(bool mirrored, TrackStyleId track_style_id);
    static std::uint8_t shift_kind(TrackStyleId track_style_id);
    template <SwitchTrackSpecialTrack const* (TrackSegmentBuildContext::*target)() const, void const* (TrackSegmentBuildContext::*secondary)() const>
    static EndShape end_shape(TrackSegmentBuildContext const* context);
};
}
