#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/beam_option.hpp"
#include "nolimits/cross_tie_flag.hpp"
#include "nolimits/game_object_registration_target.hpp"
#include "nolimits/track_attachment.hpp"
#include "nolimits/track_style_id.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct BaseObject;
struct Entity;
struct GameObject;
struct JobState;
struct RefObject;
}

namespace nolimits {
struct BoltFlangeParameters;
struct BoltInstance;
struct BoltPlacementOptions;
struct CreationMeshBuilder;
struct PathTable;
struct Track;
struct TrackTriggerListener;
struct TrackMeshOutput;

enum class TieBoltVariant;

enum class TrackMeshLevel {
    highest,
    high,
    medium,
    low,
};

struct TieStepCarry {
    std::uint32_t state = 0;
    std::uint32_t chained = 0;
};

struct TrackMeshContext {
    engine::Matrix4x3rm<float> frame;
    engine::Matrix4x3rm<float> start_frame;
    engine::Matrix4x3rm<float> end_frame;
    CrossTieFlag flags;
    TrackMeshLevel level;
    std::int32_t step_index;
    std::int32_t step_count;
    double step_begin;
    double distance_into_range;
    double range_length;
    double step_length;
    double four_dimensional_parameter;
    std::int32_t previous_slot;
    std::int32_t current_slot;
    std::int32_t next_slot;
    float sky_light_factor;
    bool sky_light_varies;
    bool open_start;
    bool open_end;
    bool first_requested;
    bool second_requested;
    bool at_first_step;
    bool at_last_step;
    bool at_piece_start;
    bool at_piece_end;
    bool chain_lift;
    bool anti_rollback;
    bool no_paint_metal;
    bool end_frame_skewed;
    bool frame_skewed;
    bool start_frame_skewed;
    TrackAttachmentType first_range_type;
    TrackAttachmentType second_range_type;
    engine::Vector3<float> texture_offset_position = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    engine::Matrix4x3rm<float> first_range_frame;
    engine::Matrix4x3rm<float> second_range_frame;
    engine::BaseObject* options;
    engine::JobState* job_state;
    CreationMeshBuilder* builder;
    PathTable* render_style;
    TrackMeshOutput* output;
    Track const* track;
    TieStepCarry* carry;
    GameObjectRegistrationTarget target;

    void place(std::int32_t is_nut, float x, float y, float z, float spread);
    void place_rotated_half_turn(std::int32_t is_nut, float x, float y, float z, float spread);
    void place_oriented(engine::Vector3<float> const* direction, std::int32_t is_nut, float x, float y, float z, float spread);
    void place_rotated_half_turn_ring(std::int32_t count, float x, float y, float z, float radius, float spread, float phase);
    void place_ring(std::int32_t count, float x, float y, float z, float radius, float spread, float phase);
    void place_bolt_flange(std::int32_t count, engine::RefObject* material, BoltFlangeParameters const* parameters, float x, float y, float height,
                           float radius, float inner_radius);
    void place_nut_flange(std::int32_t count, engine::RefObject* material, BoltFlangeParameters const* parameters, float x, float y, float height,
                          float radius, float inner_radius);
    void spawn_track_scene_object(TrackTriggerListener* description);
    void place_band_m_tie_bolts(std::int32_t nuts, TieBoltVariant variant);
    void place_dive_tie_bolts(std::int32_t nuts, TieBoltVariant variant);
    void place_arrow_4d_nuts();
    void place_arrow_4d_flange(bool nuts, float x);
    void place_gerstlauer_1200_corner_bolts(bool rotated_nut);
    void place_gerstlauer_1200_extra_bolts(bool rotated_nut);
    void add_gerstlauer_1200_frame_beams(BoxBeamOption const* box_options, bool three_tube, TrackStyleId style_id) const;
    void add_gerstlauer_1200_frame_beam(BoxBeamOption const* beam_options, bool shortened_start, bool shortened_end,
                                        engine::Matrix4x3rm<float> const* from_frame, engine::Matrix4x3rm<float> const* to_frame) const;
    void add_gerstlauer_1200_three_tube_frame_beams(BoxBeamOption const* beam_options, bool first_variant, bool second_variant, bool third_variant,
                                                    engine::Matrix4x3rm<float> const* from_frame, engine::Matrix4x3rm<float> const* to_frame) const;
    void add_gerstlauer_iic_range_tubes(engine::Matrix4x3rm<float> const& inverse, engine::Matrix4x3rm<float> const& range_frame,
                                        engine::Vector3<float> const& first_target, engine::Vector3<float> const& second_target) const;
    void add_gerstlauer_iic_up_beam(engine::Vector3<float> const& from, engine::Vector3<float> const& to) const;
    void add_gerstlauer_iic_fork_tubes(engine::Vector3<float> const& first_from, engine::Vector3<float> const& first_to,
                                       engine::Vector3<float> const& second_from, engine::Vector3<float> const& second_to) const;
    void add_tie_tube(engine::Vector3<float> const& from, engine::Vector3<float> const& to, float radius) const;
    void add_tie_tube_between(engine::Matrix4x3rm<float> const& first_frame, engine::Vector3<float> const& first_point,
                              engine::Matrix4x3rm<float> const& second_frame, engine::Vector3<float> const& second_point) const;
    void narrow_gerstlauer_extents(engine::Matrix4x3rm<float> const& first_matrix, engine::Matrix4x3rm<float> const& second_matrix, bool begin_flag,
                                   bool end_flag) const;
    void finish_carry(std::uint32_t previous, std::uint32_t pending, std::uint32_t chain) const;
    void add_chained_cross_tube(engine::Matrix4x3rm<float> const& outer, engine::Matrix4x3rm<float> const& first, engine::Vector3<float> const& first_point,
                                engine::Matrix4x3rm<float> const& second, engine::Vector3<float> const& second_point) const;
    void place_airtime_cross_tubes(engine::Matrix4x3rm<float> const* outer, engine::Matrix4x3rm<float> const* first, engine::Matrix4x3rm<float> const* second,
                                   std::int32_t places_spars, std::int32_t mirrored, std::int32_t leading, std::int32_t widened, bool chained) const;
    void place_maurer_x_train_start_nuts();
    void place_maurer_x_train_flange(bool nut);
    void place_schwarzkopf_beam(engine::Vector3<float> const& from, engine::Vector3<float> const& to, float thickness) const;
    void place_schwarzkopf_flat_beam() const;
    void add_tie_frame_beam(BoxBeamOption const* beam_options, engine::Matrix4x3rm<float> const& inverse, engine::Matrix4x3rm<float> const& from_frame,
                            engine::Vector3<float> const& from_point, engine::Matrix4x3rm<float> const& to_frame, engine::Vector3<float> const& to_point,
                            engine::Vector3<float> const& start_up, engine::Vector3<float> const& end_up, float size, float roll) const;
    void add_context_box_beam(engine::RefObject* material, BoxBeamOption const* beam_options, engine::Vector3<float> const* from,
                              engine::Vector3<float> const* to, float width, float height, float roll) const;
    void add_context_box_beam_with_up_vectors(engine::RefObject* material, BoxBeamOption const* beam_options, engine::Vector3<float> const* from,
                                              engine::Vector3<float> const* to, bool has_start_up, engine::Vector3<float> const* start_up,
                                              bool has_end_up, engine::Vector3<float> const* end_up, float width, float height, float roll) const;
    void add_context_profile_beam(engine::RefObject* material, ProfileBeamOption const* beam_options, engine::Vector3<float> const* from,
                                  engine::Vector3<float> const* to, float width, float height, float thickness, float roll) const;
    void add_context_tube(engine::RefObject* material, engine::Vector3<float> const* from, engine::Vector3<float> const* to, bool has_start_up,
                          engine::Vector3<float> const* start_up, bool has_end_up, engine::Vector3<float> const* end_up, float radius) const;
    void add_context_tube_without_up_vectors(engine::RefObject* material, engine::Vector3<float> const* from, engine::Vector3<float> const* to,
                                             float radius) const;
    void place_vekoma_flyer_flange_pair(double scaled_offset, std::int32_t pair_first, bool nut);
    void place_minetrain_flange(bool nut, float height);
    void place_minetrain_rail_bolt(engine::Vector3<float> const& point, float depth);
    void place_moto_gp_beam(engine::Matrix4x3rm<float> const& inverse, engine::Matrix4x3rm<float> const& first_frame, engine::Vector3<float> const& first_point,
                            engine::Matrix4x3rm<float> const& second_frame, engine::Vector3<float> const& second_point, bool with_up_vectors) const;
    engine::Matrix4x3rm<float> inverted_frame() const;
    void add_zierer_tube(engine::Matrix4x3rm<float> const& inverse, engine::Matrix4x3rm<float> const& from_frame, engine::Vector3<float> const& from_point,
                         engine::Matrix4x3rm<float> const& to_frame, engine::Vector3<float> const& to_point, engine::Vector3<float> const& start_up,
                         engine::Vector3<float> const& end_up, float radius) const;
    void add_zierer_box(BoxBeamOption beam_options, engine::Vector3<float> const& from, engine::Vector3<float> const& to, float width, float height) const;
    void add_zierer_framed_box(BoxBeamOption beam_options, engine::Matrix4x3rm<float> const& inverse, engine::Matrix4x3rm<float> const& from_frame,
                               engine::Vector3<float> const& from_point, engine::Matrix4x3rm<float> const& to_frame, engine::Vector3<float> const& to_point,
                               float size) const;
    void add_zierer_escape_wide_odd_step(BoxBeamOption beam_options) const;
    void add_zierer_escape_wide_end_beams(BoxBeamOption beam_options) const;
    void add_zierer_escape_narrow_odd_step() const;
    void add_zierer_escape_narrow_range_steps() const;
    void add_zierer_escape_caps(BoxBeamOption beam_options) const;
    void add_zierer_escape_wide_middle_beams(BoxBeamOption beam_options) const;
    void add_zierer_force_beam(engine::Matrix4x3rm<float> const& inverse, engine::Matrix4x3rm<float> const& from_frame, engine::Vector3<float> const& from_point,
                               engine::Matrix4x3rm<float> const& to_frame, engine::Vector3<float> const& to_point) const;
    void add_zierer_force_beam_pair(engine::Matrix4x3rm<float> const& inverse, engine::Matrix4x3rm<float> const& from_frame,
                                    engine::Vector3<float> const& first_from, engine::Vector3<float> const& second_from,
                                    engine::Matrix4x3rm<float> const& to_frame, engine::Vector3<float> const& first_to,
                                    engine::Vector3<float> const& second_to) const;
    void add_zierer_tower_wide_odd_step() const;
    void add_zierer_tower_wide_tie_beams(BoxBeamOption beam_options) const;

private:
    static std::int32_t select_bolt_or_nut_type(std::int32_t is_nut, bool is_second_variant);
    static std::uint32_t tube_options(engine::RefObject* material);
    static std::int32_t tube_segments(TrackMeshLevel level);
    void place_gerstlauer_1200_bolt(bool rotated_nut, float x, float y);
};

}
