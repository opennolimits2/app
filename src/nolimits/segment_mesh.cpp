#include "nolimits/segment_mesh.hpp"

#include "engine/allege.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_device_meshes.hpp"
#include "nolimits/steel_catwalk.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_attachment.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_end_extents.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/wood_magic.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <vector>

namespace nolimits {

namespace {
constexpr auto free_node_flags = static_cast<SupportFlag>(0x44000000);
constexpr auto beam_flag_bit_29 = static_cast<SupportFlag>(0x20000000);

constexpr double STEP_LIMIT_FLOOR = 0.5;
constexpr double STEP_LIMIT_MAXIMUM = 10.0;
constexpr double STEP_LIMIT_MINIMUM = 0.3;
constexpr double EXTENT_CLAMP = 0.05;
constexpr double FREE_STEP_MINIMUM = 0.005;
constexpr double FREE_SEARCH_EXTENT = 0x1.381d7dbf487fcp-3;

enum class RailSide {
    left = -1,
    unused = 0,
    right = 1,
};

constexpr double FLOOR_OFFSET = 0x1.381d7dbf487fcp-4;
constexpr double DECK_LOWER = -0.0508;
constexpr double DECK_UPPER = 0.0508;
constexpr double MINI_CATWALK_LOWER = -0.1016;
constexpr double RAIL_HEIGHT_FIRST = -0.127;
constexpr double RAIL_HEIGHT_SECOND = -0x1.381d7dbf487fcp-4;

constexpr float POST_SIZE = 0.0762f;
constexpr float POST_SECOND_SIZE = 0.254f;
constexpr float RAIL_SIZE = 0.1524f;
constexpr float MINI_CATWALK_SIZE = 0.1016f;
constexpr float EURO_POST_SIZE = 0.16f;
constexpr double BOX_OUTER_OFFSET = 0x1.381d7dbf487fcp-5;
constexpr float FLAT_EDGE_THRESHOLD = 0.70511305f;
constexpr double STRUT_EDGE_SHIFT = 0x1.89374b3333333p-6;
constexpr float STRUT_EDGE_EXTENSION = 0.024f;
constexpr float STRUT_PULLBACK = 0.4f;

float box4d_marker_ratio(float outer, float inner) {
    auto ratio = 0.0f;
    if (std::fabs(outer - inner) >= std::bit_cast<float>(0x34800000u)) {
        auto const quotient = inner / (outer - inner);
        auto const limited = std::fminf(std::fabs(quotient), 1.0f);
        ratio = quotient < 0.0f ? limited : ratio;
        ratio = quotient > 0.0f ? limited : ratio;
    }
    return ratio;
}

struct QuadBatchScope {
    SegmentQuadBatch batch;

    QuadBatchScope(engine::JobState* job_state, CoasterIntern* intern, PathTable* table, Track const* track, SteelCatwalkSurface surface,
                   CoasterStyleSettings const* settings, std::uint64_t color, std::uint64_t limit)
        : batch(job_state, intern, table, track, surface, settings, color, color, false, limit, false) {}
};

struct SegmentMeshBuild {
    engine::JobState* job_state;
    CoasterIntern* intern;
    PathTable* table;
    Track const* track;
    SegmentMeshOption const* options;
    CatwalkParameters const* catwalk;
    CoasterStyleSettings* settings;
    Segment* segment;
    double length;
    double start_distance;
    double end_distance;
    std::array<std::uint32_t, 2> const* rail_lights_colors;
    TrackAttachmentCollection const* collection;

    double track_length = 0;
    SegmentMeshOption mesh_options = {};
    std::uint32_t left_active = 0;
    std::uint32_t left_rail_lights = 0;
    std::uint32_t right_active = 0;
    std::uint32_t right_rail_lights = 0;
    std::uint32_t spike_vertical = false;
    double step_limit = 0;
    NLCoaster* coaster = nullptr;
    Supports* supports = nullptr;
    TrackStyle* track_style = nullptr;
    std::int32_t previous_cache_index = 0;
    std::uint32_t handrails_color = 0;
    std::uint32_t catwalk_color = 0;
    std::uint32_t tie_color = 0;
    std::uint32_t main_color = 0;
    SupportFlag first_slot_bits{};
    SupportFlag second_slot_bits{};
    SupportFlag slot_bits_four{};
    SupportFlag slot_bits_two{};
    SupportFlag slot_bits_one{};
    std::int32_t count = 0;
    std::uint32_t parity = 0;
    std::int32_t count_even = 0;
    SupportFlag mesh_type_bits{};
    SupportFlag beam_flags{};
    SupportFlag beam_base_flags{};
    engine::Matrix4x3rm<float> frame;
    SegmentQuadBatch main_batch;

    static engine::Vector3<float> place_with(engine::Matrix4x3rm<float> const& matrix, float x, float y) {
        engine::Vector3<float> const local = {x, y, 0.0f};
        engine::Vector3<float> result;
        engine::transform_point_matrix4x3rm_dispatched(matrix, local, result);
        return result;
    }

    engine::Vector3<float> place(float x, float y) const {
        return place_with(frame, x, y);
    }

    static SupportNode* marker_node(SupportBeam* beam, float position) {
        return beam_node_at(beam, beam->add_beam_node(position, BeamNodeType::standard_node));
    }

    SupportNode* add_node(engine::Vector3<float> const& point, SupportFlag node_flags) const {
        auto* const node = supports->add_free_support_node(point, &node_flags);
        return node;
    }

    static engine::Vector3<float> node_position(SupportNode* node) {
        SupportBeamFrames frames{};
        return node->position(&frames);
    }

    engine::Vector3<float> frame_up() const {
        return {frame.rows[0][1], frame.rows[1][1], frame.rows[2][1]};
    }

    engine::Vector3<float> frame_negative_forward() const {
        return {-frame.rows[0][2], -frame.rows[1][2], -frame.rows[2][2]};
    }

    SupportBeam* connect_up(SupportNode* from, SupportNode* to, std::int32_t type, SupportFlag connect_flags, float size,
                              std::uint32_t color) const {
        auto const from_position = node_position(from);
        auto const to_position = node_position(to);
        auto const axis = frame_up();
        auto const roll = roll_search_up(&from_position, &to_position, &axis);
        return supports->add_beam(from, to, type, &connect_flags, size, size, roll, color);
    }

    SupportBeam* connect_up_with(engine::Matrix4x3rm<float> const& matrix, SupportNode* from, SupportNode* to, std::int32_t type,
                                   SupportFlag connect_flags, float size, std::uint32_t color) const {
        auto const from_position = node_position(from);
        auto const to_position = node_position(to);
        engine::Vector3<float> const axis = {matrix.rows[0][1], matrix.rows[1][1], matrix.rows[2][1]};
        auto const roll = roll_search_up(&from_position, &to_position, &axis);
        return supports->add_beam(from, to, type, &connect_flags, size, size, roll, color);
    }

    SupportBeam* connect_down(SupportNode* from, SupportNode* to, std::int32_t type, SupportFlag connect_flags, float size,
                                std::uint32_t color) const {
        auto const from_position = node_position(from);
        auto const to_position = node_position(to);
        auto const axis = frame_negative_forward();
        auto const roll = roll_search_down(&from_position, &to_position, &axis);
        return supports->add_beam(from, to, type, &connect_flags, size, size, roll, color);
    }

    static SupportNode* beam_node_at(SupportBeam* beam, std::int32_t index) {
        auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
        ASSERT_VECTOR_INDEX(position, beam->beam_nodes.size());
        return beam->beam_nodes[position].get();
    }

    bool prepare();
    void begin();
    void build_posts();
    bool build_band_ladders();
    void build_center_floor();
    void build_side_sheets();
    void build_rail_struts();
    void build_strut_object(engine::Matrix4x3rm<float> const& strut_frame, engine::Vector3<float> const& lower_point, engine::Vector3<float> const& upper_point,
                            bool strut_flag);
    void build_box4d_supports(SupportFlag euro_flags, SupportFlag ladder_flags);
    void build_box4d_support(Box4dCatwalkSupport const* support, SupportFlag euro_flags, SupportFlag ladder_flags, SupportFlag box_flags,
                             std::int32_t index);
    void build_eurofighter_supports(SupportFlag euro_flags);
    void build_eurofighter_support(EurofighterCatwalkSupport const* support, EurofighterCatwalkSpine const& spine, SupportFlag euro_flags,
                                   std::int32_t index);
    void build_band_ladder(BandMCatwalkSupport const* band, SupportFlag ladder_flags, std::int32_t index, bool pitch_unusable, double pitch_limit,
                           float single_ladder_y, float band_y, float rail_x, float single_x, float negative_single_x);
};

bool SegmentMeshBuild::prepare() {
    track_length = track->trace_length(TrackTrace::center);
    auto const requested = *options;
    auto const left_enabled = catwalk->left_steel_catwalk;
    left_active = left_enabled && has_flag(requested, SegmentMeshOption::left_catwalk);
    left_rail_lights = left_active == 1 && has_flag(requested, SegmentMeshOption::left_rail_lights);
    mesh_options = requested;
    auto const right_enabled = catwalk->right_steel_catwalk;
    right_active = right_enabled && has_flag(requested, SegmentMeshOption::right_catwalk);
    right_rail_lights = right_active == 1 && has_flag(requested, SegmentMeshOption::right_rail_lights);
    spike_vertical = catwalk->spike_vertical;
    auto const extents = track->segment_extents_quadruple(length, start_distance, end_distance, 0.5);
    auto const floored = extents.third < STEP_LIMIT_FLOOR ? STEP_LIMIT_FLOOR : extents.third;
    auto reciprocal = 1.0 / floored;
    if (!(floored >= 0x1p-22)) {
        reciprocal = STEP_LIMIT_MAXIMUM;
    }
    auto const limited = reciprocal >= STEP_LIMIT_MAXIMUM ? STEP_LIMIT_MAXIMUM : reciprocal;
    step_limit = !(reciprocal <= STEP_LIMIT_MINIMUM) ? limited : STEP_LIMIT_MINIMUM;
    auto start = start_distance;
    auto end = end_distance;
    auto type_bits = static_cast<SupportFlag>(0x44000000) | SupportFlag::open_caps_for_lods;
    if (track->is_movable_branch()) {
        TrackEndExtents track_extents{};
        track->end_extents(track_extents);
        auto first = track_extents.first_lateral;
        auto second = track_extents.second_lateral;
        first = (first < EXTENT_CLAMP && first > 0.0) ? EXTENT_CLAMP : first;
        second = (second < EXTENT_CLAMP && second > 0.0) ? EXTENT_CLAMP : second;
        auto const remaining = (length - first) - second;
        if (remaining < 0.1) {
            return false;
        }
        end = end - second;
        start = first + start;
        length = remaining;
        type_bits = static_cast<SupportFlag>(0x54000000) | SupportFlag::open_caps_for_lods;
    }
    start_distance = start;
    end_distance = end;
    mesh_type_bits = type_bits;
    return true;
}

void SegmentMeshBuild::build_posts() {
    if (count_even < 0) {
        return;
    }
    auto const* const band = catwalk->band_m_support.get();
    SupportNode* previous_left_outer = nullptr;
    SupportNode* previous_left_inner = nullptr;
    SupportNode* previous_left_band = nullptr;
    SupportNode* previous_right_outer = nullptr;
    SupportNode* previous_right_inner = nullptr;
    SupportNode* previous_right_band = nullptr;
    engine::Vector3<float> left_band_previous_first;
    engine::Vector3<float> left_band_previous_second;
    engine::Vector3<float> right_band_previous_first;
    engine::Vector3<float> right_band_previous_second;
    std::int32_t index = 0;
    for (;;) {
        auto const position = segment_boundary_position(index, count_even, track_length, length, start_distance, end_distance);
        track->structure_frame(spike_vertical, frame, nullptr, position);
        if (left_active != 0) {
            auto const step_x = catwalk->step_x;
            auto const step_y = static_cast<float>(catwalk->step_y);
            auto const step_width = catwalk->step_width;
            auto* const outer = add_node(place(-static_cast<float>(step_x), step_y), free_node_flags);
            if (previous_left_outer != nullptr && outer != nullptr) {
                auto outer_flags = beam_flags;
                supports->add_beam(previous_left_outer, outer, 8, &outer_flags, POST_SIZE, POST_SECOND_SIZE, 0.0f, handrails_color);
            }
            auto* const inner = add_node(place(-static_cast<float>(step_x + step_width), step_y), free_node_flags);
            if (previous_left_inner != nullptr && inner != nullptr) {
                auto inner_flags = beam_flags;
                supports->add_beam(previous_left_inner, inner, 8, &inner_flags, POST_SIZE, POST_SECOND_SIZE, engine::radians(180.0f), handrails_color);
            }
            if (band != nullptr && band->mini_catwalk) {
                auto const band_x = -static_cast<float>(band->mini_catwalk_x);
                auto const band_y = static_cast<float>(catwalk->step_y + FLOOR_OFFSET + DECK_LOWER);
                auto const shifted = static_cast<double>(band_x);
                auto const first_x = static_cast<float>(band->mini_catwalk_width * -0.5 + shifted);
                auto const upper_y = static_cast<float>(static_cast<double>(band_y) + DECK_UPPER);
                auto const first_point = place(first_x, upper_y);
                auto const second_x = static_cast<float>(band->mini_catwalk_width * 0.5 + shifted);
                auto const second_point = place(second_x, upper_y);
                auto const band_point = place(band_x, band_y);
                auto* const band_node = add_node(band_point, free_node_flags);
                if (band_node != nullptr && previous_left_band != nullptr) {
                    connect_up(previous_left_band, band_node, 4, beam_flags, MINI_CATWALK_SIZE, handrails_color);
                    main_batch.append_quad(&left_band_previous_first, &left_band_previous_second, &second_point, &first_point);
                }
                left_band_previous_first = first_point;
                left_band_previous_second = second_point;
                previous_left_band = band_node;
            }
            previous_left_outer = outer;
            previous_left_inner = inner;
        }
        if (right_active != 0) {
            auto const step_x = catwalk->step_x;
            auto const step_y = static_cast<float>(catwalk->step_y);
            auto const step_width = catwalk->step_width;
            auto* const outer = add_node(place(static_cast<float>(step_x), step_y), free_node_flags);
            if (previous_right_outer != nullptr && outer != nullptr) {
                auto outer_flags = beam_flags;
                supports->add_beam(previous_right_outer, outer, 8, &outer_flags, POST_SIZE, POST_SECOND_SIZE, engine::radians(180.0f), handrails_color);
            }
            auto* const inner = add_node(place(static_cast<float>(step_x + step_width), step_y), free_node_flags);
            if (previous_right_inner != nullptr && inner != nullptr) {
                auto inner_flags = beam_flags;
                supports->add_beam(previous_right_inner, inner, 8, &inner_flags, POST_SIZE, POST_SECOND_SIZE, 0.0f, handrails_color);
            }
            if (band != nullptr && band->mini_catwalk) {
                auto const band_x = static_cast<float>(band->mini_catwalk_x);
                auto const band_y = static_cast<float>(catwalk->step_y + FLOOR_OFFSET + DECK_LOWER);
                auto const shifted = static_cast<double>(band_x);
                auto const first_x = static_cast<float>(band->mini_catwalk_width * -0.5 + shifted);
                auto const upper_y = static_cast<float>(static_cast<double>(band_y) + DECK_UPPER);
                auto const first_point = place(first_x, upper_y);
                auto const second_x = static_cast<float>(band->mini_catwalk_width * 0.5 + shifted);
                auto const second_point = place(second_x, upper_y);
                auto const band_point = place(band_x, band_y);
                auto* const band_node = add_node(band_point, free_node_flags);
                if (band_node != nullptr && previous_right_band != nullptr) {
                    connect_up(previous_right_band, band_node, 4, beam_flags, MINI_CATWALK_SIZE, handrails_color);
                    main_batch.append_quad(&right_band_previous_first, &right_band_previous_second, &second_point, &first_point);
                }
                right_band_previous_first = first_point;
                right_band_previous_second = second_point;
                previous_right_band = band_node;
            }
            previous_right_outer = outer;
            previous_right_inner = inner;
        }
        ++index;
        if (count_even + 1 == index) {
            break;
        }
    }
}

bool SegmentMeshBuild::build_band_ladders() {
    auto const* const band = catwalk->band_m_support.get();
    auto const ladder_flags = beam_base_flags | SupportFlag::absolute_roll;
    if (band == nullptr) {
        return true;
    }
    auto const slot = track_style->mapped_slot(segment);
    if (count_even < 0) {
        return false;
    }
    auto const spine = band->spine(slot);
    auto const band_y_value = spine.y;
    auto const single_ladder_y = static_cast<float>(band_y_value + FLOOR_OFFSET);
    auto const single_x = static_cast<float>(spine.single_x);
    auto const negative_single_x = -single_x;
    auto const pitch = length / static_cast<double>(count_even);
    auto scaled_pitch = pitch * 0.99;
    if (count_even == 0) {
        scaled_pitch = 0.0;
    }
    auto const pitch_limit = scaled_pitch < step_limit ? scaled_pitch : step_limit;
    auto const pitch_unusable = !(pitch_limit > 0.0) || !(pitch_limit >= FREE_STEP_MINIMUM);
    auto const band_y = static_cast<float>(band_y_value);
    auto const rail_x = static_cast<float>(spine.x);
    for (std::int32_t index = 0;; ++index) {
        auto const last = index == count_even;
        if ((index & 1) != 0) {
            build_band_ladder(band, ladder_flags, index, pitch_unusable, pitch_limit, single_ladder_y, band_y, rail_x, single_x, negative_single_x);
        }
        if (last) {
            break;
        }
    }
    return true;
}

void SegmentMeshBuild::build_band_ladder(BandMCatwalkSupport const* band, SupportFlag ladder_flags, std::int32_t index, bool pitch_unusable,
                                         double pitch_limit, float single_ladder_y, float band_y, float rail_x, float single_x,
                                         float negative_single_x) {
    auto const closed_circuit = track->is_closed_circuit();
    auto const position = segment_boundary_position(index, count_even, track_length, length, start_distance, end_distance);
    auto mode = TrackAttachmentSide::catwalks;
    auto free_position = position;
    if (collection->find_span(&mode, false, position, FREE_SEARCH_EXTENT, 0.0, 0.0).type != TrackAttachmentType::none) {
        if (pitch_unusable) {
            return;
        }
        auto offset = FREE_STEP_MINIMUM;
        for (;;) {
            auto const below = advance_track_position(closed_circuit, false, track_length, position, -offset);
            auto const above = advance_track_position(closed_circuit, false, track_length, position, offset);
            free_position = below;
            if (collection->find_span(&mode, false, below, FREE_SEARCH_EXTENT, 0.0, 0.0).type == TrackAttachmentType::none) {
                break;
            }
            free_position = above;
            if (collection->find_span(&mode, false, above, FREE_SEARCH_EXTENT, 0.0, 0.0).type == TrackAttachmentType::none) {
                break;
            }
            offset = offset + FREE_STEP_MINIMUM;
            if (!(offset <= pitch_limit)) {
                return;
            }
        }
    }
    if (free_position < 0.0) {
        return;
    }
    track->structure_frame(spike_vertical, frame, nullptr, free_position);
    SupportNode* left_upper = nullptr;
    SupportNode* right_upper = nullptr;
    auto const step_y_double = catwalk->step_y;
    auto const rail_y = static_cast<float>(step_y_double + RAIL_HEIGHT_FIRST + RAIL_HEIGHT_SECOND);
    if (left_active != 0) {
        auto const step_x = catwalk->step_x;
        auto const step_width = catwalk->step_width;
        auto* const first = add_node(place(-static_cast<float>(step_x), rail_y), free_node_flags);
        auto* const second = add_node(place(-static_cast<float>(step_x + step_width), rail_y), free_node_flags);
        auto* const beam = connect_up(first, second, 4, beam_flags, RAIL_SIZE, handrails_color);
        left_upper = first;
        auto const relative_x = band->relative_x;
        if (!(relative_x == 0.0)) {
            left_upper = second;
            if (!(relative_x == 1.0)) {
                left_upper = beam_node_at(beam, beam->add_beam_node(static_cast<float>(relative_x), BeamNodeType::standard_node));
            }
        }
        if (band->mini_catwalk) {
            auto const mini_x = -static_cast<float>(band->mini_catwalk_x);
            auto* const mini_first = add_node(place(mini_x, single_ladder_y), free_node_flags);
            auto const mini_second_y = static_cast<float>(step_y_double + FLOOR_OFFSET + MINI_CATWALK_LOWER);
            auto* const mini_second = add_node(place(mini_x, mini_second_y), free_node_flags);
            connect_down(mini_first, mini_second, 4, ladder_flags, MINI_CATWALK_SIZE, handrails_color);
        }
    }
    if (right_active != 0) {
        auto const step_x = catwalk->step_x;
        auto const step_width = catwalk->step_width;
        auto* const first = add_node(place(static_cast<float>(step_x), rail_y), free_node_flags);
        auto* const second = add_node(place(static_cast<float>(step_x + step_width), rail_y), free_node_flags);
        auto* const beam = connect_up(first, second, 4, beam_flags, RAIL_SIZE, handrails_color);
        right_upper = first;
        auto const relative_x = band->relative_x;
        if (!(relative_x == 0.0)) {
            right_upper = second;
            if (!(relative_x == 1.0)) {
                right_upper = beam_node_at(beam, beam->add_beam_node(static_cast<float>(relative_x), BeamNodeType::standard_node));
            }
        }
        if (band->mini_catwalk) {
            auto const mini_x = static_cast<float>(band->mini_catwalk_x);
            auto* const mini_first = add_node(place(mini_x, single_ladder_y), free_node_flags);
            auto const mini_second_y = static_cast<float>(step_y_double + FLOOR_OFFSET + MINI_CATWALK_LOWER);
            auto* const mini_second = add_node(place(mini_x, mini_second_y), free_node_flags);
            connect_down(mini_first, mini_second, 4, ladder_flags, MINI_CATWALK_SIZE, handrails_color);
        }
    }
    if (left_upper != nullptr && right_upper != nullptr) {
        auto* const left_foot = add_node(place(-rail_x, band_y), free_node_flags);
        auto* const right_foot = add_node(place(rail_x, band_y), free_node_flags);
        connect_up(left_upper, left_foot, 4, beam_flags, RAIL_SIZE, handrails_color);
        connect_up(left_foot, right_foot, 4, beam_flags, RAIL_SIZE, handrails_color);
        connect_up(right_foot, right_upper, 4, beam_flags, RAIL_SIZE, handrails_color);
        return;
    }
    if (left_upper != nullptr) {
        auto* const left_foot = add_node(place(-rail_x, band_y), free_node_flags);
        auto* const single_foot = add_node(place(single_x, band_y), free_node_flags);
        connect_up(left_upper, left_foot, 4, beam_flags, RAIL_SIZE, handrails_color);
        connect_up(left_foot, single_foot, 4, beam_flags, RAIL_SIZE, handrails_color);
        return;
    }
    if (right_upper != nullptr) {
        auto* const single_foot = add_node(place(negative_single_x, band_y), free_node_flags);
        auto* const right_foot = add_node(place(rail_x, band_y), free_node_flags);
        connect_up(single_foot, right_foot, 4, beam_flags, RAIL_SIZE, handrails_color);
        connect_up(right_foot, right_upper, 4, beam_flags, RAIL_SIZE, handrails_color);
    }
}

void SegmentMeshBuild::build_eurofighter_supports(SupportFlag euro_flags) {
    auto const* const support = catwalk->eurofighter_support.get();
    if (support == nullptr) {
        return;
    }
    auto const spine = support->spine(track_style->mapped_slot(segment));
    if (count_even < 0) {
        return;
    }
    for (std::int32_t index = 0;; ++index) {
        auto const last = index == count_even;
        if ((index & 1) != 0) {
            build_eurofighter_support(support, spine, euro_flags, index);
        }
        if (last) {
            break;
        }
    }
}

void SegmentMeshBuild::build_eurofighter_support(EurofighterCatwalkSupport const* support, EurofighterCatwalkSpine const& spine, SupportFlag euro_flags,
                                                 std::int32_t index) {
    auto const position = segment_boundary_position(index, count_even, track_length, length, start_distance, end_distance);
    engine::Matrix4x3rm<float> raw_frame;
    track->structure_frame(spike_vertical, frame, &raw_frame, position);
    auto const step_x = catwalk->step_x;
    auto const step_y = catwalk->step_y;
    auto const step_width = catwalk->step_width;
    auto const support_y = spine.y;
    auto const flange_x_double = support->flange_x;
    auto const tie_color = !support->spine_color ? settings->tie_color : settings->main_color;
    SupportNode* cross_tie_node = nullptr;
    if ((support->cross_tie | support->cross_tie_arm) != 0 && track_style->allows_support_cross_ties(segment)) {
        auto mode = TrackAttachmentSide::ties;
        if (collection->find_span(&mode, false, position, 0.0, 0.0, 0.0).type == TrackAttachmentType::none) {
            if (support->cross_tie != 0) {
                auto const half_width = static_cast<float>(support->cross_tie_width * 0.5);
                auto* const first = add_node(place_with(raw_frame, -half_width, 0.0f), free_node_flags);
                auto* const second = add_node(place_with(raw_frame, half_width, 0.0f), free_node_flags);
                auto const first_position = node_position(first);
                auto const second_position = node_position(second);
                engine::Vector3<float> const axis = {raw_frame.rows[0][1], raw_frame.rows[1][1], raw_frame.rows[2][1]};
                auto const roll = roll_search_up(&first_position, &second_position, &axis);
                auto tie_flags = euro_flags;
                auto* const beam = supports->add_beam(first, second, 5, &tie_flags, 0.095f, 0.07f,
                                                      roll, tie_color);
                cross_tie_node = marker_node(beam, 0.5f);
            } else {
                cross_tie_node = add_node(place_with(raw_frame, 0.0f, static_cast<float>(support->cross_tie_arm_y)), free_node_flags);
            }
        }
    }
    auto const support_y_float = static_cast<float>(support_y);
    auto middle_x = 0.0f;
    if (left_active != right_active && spine.single_x > 0.0) {
        middle_x = right_active != 0 ? -static_cast<float>(spine.single_x) : static_cast<float>(spine.single_x);
    }
    auto* const middle = add_node(place(middle_x, support_y_float), free_node_flags);
    if (cross_tie_node != nullptr) {
        auto middle_flags = beam_flags;
        supports->add_beam(cross_tie_node, middle, 1, &middle_flags, EURO_POST_SIZE, 0.0f, 0.0f, tie_color);
    }
    auto const upper_y = static_cast<float>(step_y + RAIL_HEIGHT_FIRST + -0x1.381d7dbf487fcp-3);
    auto const center_x = static_cast<float>(step_width * 0.5 + step_x);
    auto const flange_x = static_cast<float>(flange_x_double);
    if (left_active != 0) {
        auto const rail_y = static_cast<float>(step_y + RAIL_HEIGHT_FIRST + RAIL_HEIGHT_SECOND);
        auto* const outer = add_node(place(-static_cast<float>(step_x), rail_y), free_node_flags);
        auto* const inner = add_node(place(-static_cast<float>(step_x + step_width), rail_y), free_node_flags);
        connect_up(outer, inner, 4, beam_flags, RAIL_SIZE, handrails_color);
        auto const negative_center = -center_x;
        auto* const upper = add_node(place(negative_center, upper_y), free_node_flags);
        auto* const lower = add_node(place(negative_center, support_y_float), free_node_flags);
        auto* const flange = add_node(place(-flange_x, support_y_float), free_node_flags);
        auto upper_post_flags = beam_flags;
        supports->add_beam(upper, lower, 1, &upper_post_flags, EURO_POST_SIZE, 0.0f, 0.0f, handrails_color);
        auto lower_post_flags = beam_flags;
        auto* const lower_beam = supports->add_beam(lower, flange, 1, &lower_post_flags, EURO_POST_SIZE, 0.0f, 0.0f, handrails_color);
        auto flange_tie_flags = beam_flags;
        auto* const flange_beam = supports->add_beam(flange, middle, 1, &flange_tie_flags, EURO_POST_SIZE, 0.0f, 0.0f, tie_color);
        lower_beam->add_beam_node(1.0f, BeamNodeType::flange);
        flange_beam->add_beam_node(0.0f, BeamNodeType::flange);
    }
    if (right_active != 0) {
        auto const rail_y = static_cast<float>(step_y + RAIL_HEIGHT_FIRST + RAIL_HEIGHT_SECOND);
        auto* const outer = add_node(place(static_cast<float>(step_x), rail_y), free_node_flags);
        auto* const inner = add_node(place(static_cast<float>(step_x + step_width), rail_y), free_node_flags);
        connect_up(outer, inner, 4, beam_flags, RAIL_SIZE, handrails_color);
        auto* const flange = add_node(place(flange_x, support_y_float), free_node_flags);
        auto* const lower = add_node(place(center_x, support_y_float), free_node_flags);
        auto* const upper = add_node(place(center_x, upper_y), free_node_flags);
        auto flange_tie_flags = beam_flags;
        auto* const flange_beam = supports->add_beam(middle, flange, 1, &flange_tie_flags, EURO_POST_SIZE, 0.0f, 0.0f, tie_color);
        auto lower_post_flags = beam_flags;
        auto* const lower_beam = supports->add_beam(flange, lower, 1, &lower_post_flags, EURO_POST_SIZE, 0.0f, 0.0f, handrails_color);
        auto upper_post_flags = beam_flags;
        supports->add_beam(lower, upper, 1, &upper_post_flags, EURO_POST_SIZE, 0.0f, 0.0f, handrails_color);
        flange_beam->add_beam_node(1.0f, BeamNodeType::flange);
        lower_beam->add_beam_node(0.0f, BeamNodeType::flange);
    }
}

void SegmentMeshBuild::build_box4d_supports(SupportFlag euro_flags, SupportFlag ladder_flags) {
    auto const* const support = catwalk->box4d_support.get();
    if (support == nullptr || count_even < 0) {
        return;
    }
    auto const box_flags = beam_flags | SupportFlag::open_end_cap;
    for (std::int32_t index = 0;; ++index) {
        auto const last = index == count_even;
        if ((index & 1) != 0) {
            build_box4d_support(support, euro_flags, ladder_flags, box_flags, index);
        }
        if (last) {
            break;
        }
    }
}

void SegmentMeshBuild::build_box4d_support(Box4dCatwalkSupport const* support, SupportFlag euro_flags, SupportFlag ladder_flags,
                                           SupportFlag box_flags, std::int32_t index) {
    auto const position = segment_boundary_position(index, count_even, track_length, length, start_distance, end_distance);
    engine::Matrix4x3rm<float> raw_frame;
    track->structure_frame(spike_vertical, frame, &raw_frame, position);
    auto const step_x = catwalk->step_x;
    auto const step_y = catwalk->step_y;
    auto const step_width = catwalk->step_width;
    auto const upright_y = static_cast<float>(step_y + RAIL_HEIGHT_FIRST + RAIL_HEIGHT_SECOND);
    auto const lowered_y = static_cast<float>(support->lowered_y);
    auto const box_y = support->lowered == 0 ? upright_y : lowered_y;
    SupportNode* cross_tie_node = nullptr;
    if (support->cross_tie != 0 && track_style->allows_support_cross_ties(segment)) {
        auto mode = TrackAttachmentSide::ties;
        if (collection->find_span(&mode, false, position, 0.0, 0.0, 0.0).type == TrackAttachmentType::none) {
            auto const half_width = static_cast<float>(support->cross_tie_width * 0.5);
            auto* const first = add_node(place_with(raw_frame, -half_width, 0.0f), free_node_flags);
            auto* const second = add_node(place_with(raw_frame, half_width, 0.0f), free_node_flags);
            auto tie_flags = euro_flags;
            auto const first_position = node_position(first);
            auto const second_position = node_position(second);
            engine::Vector3<float> const axis = {raw_frame.rows[0][1], raw_frame.rows[1][1], raw_frame.rows[2][1]};
            auto const roll = roll_search_up(&first_position, &second_position, &axis);
            auto* const beam = supports->add_beam(first, second, 5, &tie_flags, 0.095f, 0.07f,
                                                  roll, settings->tie_color);
            cross_tie_node = marker_node(beam, 0.5f);
        }
    }
    SupportNode* marker = nullptr;
    auto const rail_x = static_cast<float>(support->x);
    auto const flange_x = static_cast<float>(support->flange_x);
    auto const closed_bits = support->closed == 0 ? SupportFlag::open_end_cap : SupportFlag{};
    auto const ladder_closed_flags = beam_flags | closed_bits | SupportFlag::open_start_cap;
    if (left_active != 0) {
        auto const outer_x = -static_cast<float>(step_x + step_width + BOX_OUTER_OFFSET);
        auto const negative_x = -rail_x;
        auto const inner_x = (right_active != 0 && rail_x < 0.0f) ? 0.0f : negative_x;
        auto* const first = add_node(place(outer_x, box_y), free_node_flags);
        auto const negative_flange = -flange_x;
        auto* const second = add_node(place(negative_flange, box_y), free_node_flags);
        auto* const third = add_node(place(inner_x, box_y), free_node_flags);
        auto* const first_beam = connect_up(first, second, 5, box_flags, RAIL_SIZE, handrails_color);
        auto const main_color = settings->main_color;
        auto* const second_beam = connect_up(second, third, 5, ladder_closed_flags, RAIL_SIZE, main_color);
        first_beam->add_beam_node(1.0f, BeamNodeType::flange);
        second_beam->add_beam_node(0.0f, BeamNodeType::flange);
        if (right_active != 0) {
            marker = marker_node(second_beam, 1.0f);
        } else {
            marker = marker_node(second_beam, box4d_marker_ratio(inner_x, negative_flange));
        }
        if (support->lowered != 0) {
            auto const lowered_x = -static_cast<float>(step_x + step_width);
            auto const upper_y = box_y + POST_SIZE;
            auto const lower_y = upright_y + POST_SIZE;
            auto* const lowered_first = add_node(place(lowered_x, upper_y), free_node_flags);
            auto* const lowered_second = add_node(place(lowered_x, lower_y), free_node_flags);
            connect_down(lowered_first, lowered_second, 4, ladder_flags, MINI_CATWALK_SIZE, handrails_color);
            auto const side_x = -static_cast<float>(step_x);
            auto* const side_first = add_node(place(side_x, upper_y), free_node_flags);
            auto* const side_second = add_node(place(side_x, lower_y), free_node_flags);
            connect_down(side_first, side_second, 4, ladder_flags, MINI_CATWALK_SIZE, handrails_color);
        }
    }
    if (right_active != 0) {
        auto const outer_x = static_cast<float>(step_x + step_width + BOX_OUTER_OFFSET);
        auto const inner_x = (left_active != 0 && rail_x < 0.0f) ? 0.0f : rail_x;
        auto* const first = add_node(place(outer_x, box_y), free_node_flags);
        auto* const second = add_node(place(flange_x, box_y), free_node_flags);
        auto* const third = add_node(place(inner_x, box_y), free_node_flags);
        auto* const first_beam = connect_up(first, second, 5, box_flags, RAIL_SIZE, handrails_color);
        auto const main_color = settings->main_color;
        auto* const second_beam = connect_up(second, third, 5, ladder_closed_flags, RAIL_SIZE, main_color);
        first_beam->add_beam_node(1.0f, BeamNodeType::flange);
        second_beam->add_beam_node(0.0f, BeamNodeType::flange);
        if (left_active == 0) {
            marker = marker_node(second_beam, box4d_marker_ratio(inner_x, flange_x));
        }
        if (support->lowered != 0) {
            auto const lowered_x = static_cast<float>(step_x + step_width);
            auto const upper_y = box_y + POST_SIZE;
            auto const lower_y = upright_y + POST_SIZE;
            auto* const lowered_first = add_node(place(lowered_x, upper_y), free_node_flags);
            auto* const lowered_second = add_node(place(lowered_x, lower_y), free_node_flags);
            connect_down(lowered_first, lowered_second, 4, ladder_flags, MINI_CATWALK_SIZE, handrails_color);
            auto const side_x = static_cast<float>(step_x);
            auto* const side_first = add_node(place(side_x, upper_y), free_node_flags);
            auto* const side_second = add_node(place(side_x, lower_y), free_node_flags);
            connect_down(side_first, side_second, 4, ladder_flags, MINI_CATWALK_SIZE, handrails_color);
        }
    }
    if (cross_tie_node != nullptr && marker != nullptr) {
        connect_down(marker, cross_tie_node, 4, ladder_flags, MINI_CATWALK_SIZE, settings->tie_color);
    }
}

void SegmentMeshBuild::build_center_floor() {
    auto const floor_enabled = (catwalk->center_floor | catwalk->bminv_center_floor) != 0;
    auto const left_missing = left_active ^ 1;
    auto const right_missing = right_active ^ 1;
    if (!floor_enabled || (left_missing & 1) != 0 || right_missing != 0) {
        return;
    }
    auto const surface = has_flag(mesh_options, SegmentMeshOption::transparent) ? SteelCatwalkSurface::catwalk_c : SteelCatwalkSurface::catwalk_floor;
    QuadBatchScope floor_scope(job_state, intern, table, track, surface, settings, catwalk_color, 9);
    auto& floor_batch = floor_scope.batch;
    auto const flange_thickness = static_cast<double>(0.0254f);
    if (count_even >= 1) {
        std::int32_t index = 0;
        for (;;) {
            auto const first_position = segment_boundary_position(index, count_even, track_length, length, start_distance, end_distance);
            track->structure_frame(spike_vertical, frame, nullptr, first_position);
            engine::Matrix4x3rm<float> next_frame;
            auto const second_position = segment_boundary_position(index + 1, count_even, track_length, length, start_distance, end_distance);
            track->structure_frame(spike_vertical, next_frame, nullptr, second_position);
            auto const step_x = catwalk->step_x;
            float left_x;
            float right_x;
            double height;
            if (catwalk->bminv_center_floor) {
                left_x = static_cast<float>(BOX_OUTER_OFFSET - step_x);
                right_x = static_cast<float>(step_x + -BOX_OUTER_OFFSET);
                height = flange_thickness * 0.5 + (catwalk->step_y + RAIL_HEIGHT_FIRST);
            } else {
                right_x = static_cast<float>(step_x);
                left_x = -right_x;
                height = flange_thickness * 0.5 + (catwalk->step_y + -RAIL_HEIGHT_FIRST);
            }
            auto const floor_y = static_cast<float>(height);
            auto const first_point = place_with(frame, left_x, floor_y);
            auto const second_point = place_with(frame, right_x, floor_y);
            auto const third_point = place_with(next_frame, right_x, floor_y);
            auto const fourth_point = place_with(next_frame, left_x, floor_y);
            floor_batch.append_quad(&first_point, &second_point, &third_point, &fourth_point);
            ++index;
            if (count_even == index) {
                break;
            }
        }
    }
    if (catwalk->bminv_center_floor && count_even >= 0) {
        SupportNode* previous_left = nullptr;
        std::int32_t index = 0;
        auto const limit = count_even + 1;
        for (;;) {
            auto const position = segment_boundary_position(index, count_even, track_length, length, start_distance, end_distance);
            engine::Matrix4x3rm<float> brace_frame;
            track->structure_frame(spike_vertical, brace_frame, nullptr, position);
            auto const brace_y = static_cast<float>(catwalk->step_y + RAIL_HEIGHT_FIRST + -BOX_OUTER_OFFSET);
            auto const brace_x = static_cast<float>(catwalk->step_x + BOX_OUTER_OFFSET);
            auto* const left = add_node(place_with(brace_frame, -brace_x, brace_y), free_node_flags);
            auto* const right = add_node(place_with(brace_frame, brace_x, brace_y), free_node_flags);
            connect_up_with(brace_frame, left, right, 4, beam_flags, POST_SIZE, handrails_color);
            if (previous_left != nullptr) {
                connect_up_with(brace_frame, previous_left, right, 4, beam_flags, POST_SIZE, handrails_color);
            }
            previous_left = left;
            ++index;
            if (limit == index) {
                break;
            }
        }
    }
    floor_batch.flush();
}

void SegmentMeshBuild::build_side_sheets() {
    auto const surface = has_flag(mesh_options, SegmentMeshOption::transparent) ? SteelCatwalkSurface::catwalk_c : SteelCatwalkSurface::catwalk_floor;
    QuadBatchScope left_scope(job_state, intern, table, track, surface, settings, catwalk_color, 3);
    QuadBatchScope right_scope(job_state, intern, table, track, surface, settings, catwalk_color, 3);
    auto& left_batch = left_scope.batch;
    auto& right_batch = right_scope.batch;
    std::vector<engine::Matrix4x3rm<float>> frames;
    auto const transparent = has_flag(mesh_options, SegmentMeshOption::transparent);
    auto const run_frames = [&]() {
        build_catwalk_frame_run(job_state, intern, table, track, settings, catwalk_color, false, &frames, catwalk, left_active != 0, right_active != 0,
                                transparent);
    };
    auto const flange_thickness = static_cast<double>(0.0254f);
    auto const negative_flange_thickness = -flange_thickness;
    if (count_even >= 1) {
        for (std::int32_t index = 1;; ++index) {
            auto const last = index == count_even;
            engine::Matrix4x3rm<float> frame_a;
            auto const first_position = segment_boundary_position(index - 1, count_even, track_length, length, start_distance, end_distance);
            track->structure_frame(spike_vertical, frame_a, nullptr, first_position);
            engine::Matrix4x3rm<float> frame_b;
            auto const second_position = segment_boundary_position(index, count_even, track_length, length, start_distance, end_distance);
            track->structure_frame(spike_vertical, frame_b, nullptr, second_position);
            auto const delta_x = frame_b.rows[0][3] - frame_a.rows[0][3];
            auto const delta_y = frame_b.rows[1][3] - frame_a.rows[1][3];
            auto const delta_z = frame_b.rows[2][3] - frame_a.rows[2][3];
            auto const horizontal = std::sqrt(delta_x * delta_x + delta_z * delta_z);
            auto const angle = std::fabs(std::atan2(delta_y, horizontal));
            if (!(angle < std::bit_cast<float>(0x3e90683bu))) {
                left_batch.flush();
                right_batch.flush();
                frames.push_back(frame_a);
                if (last) {
                    frames.push_back(frame_b);
                }
                if (last) {
                    break;
                }
                continue;
            }
            if (!frames.empty()) {
                frames.push_back(frame_a);
                run_frames();
                frames.clear();
            }
            auto const step_x = catwalk->step_x;
            auto const step_y = catwalk->step_y;
            auto const lifted_y = step_y + -RAIL_HEIGHT_FIRST;
            float outer_x;
            float inner_x;
            float height;
            if (catwalk->top_floor) {
                height = static_cast<float>(flange_thickness * 0.5 + lifted_y);
                outer_x = static_cast<float>(step_x);
                inner_x = static_cast<float>((step_x + catwalk->step_width) + -0x1.f36263487fcb8p-6);
            } else {
                auto const lowered = negative_flange_thickness * 0.5 + lifted_y;
                height = static_cast<float>(lowered + -0.02f);
                outer_x = static_cast<float>(step_x + BOX_OUTER_OFFSET);
                inner_x = static_cast<float>((step_x + catwalk->step_width) + -BOX_OUTER_OFFSET);
            }
            if (left_active != 0) {
                auto const negative_inner = -inner_x;
                auto const first_point = place_with(frame_a, negative_inner, height);
                auto const negative_outer = -outer_x;
                auto const second_point = place_with(frame_a, negative_outer, height);
                auto const third_point = place_with(frame_b, negative_outer, height);
                auto const fourth_point = place_with(frame_b, negative_inner, height);
                left_batch.append_quad(&first_point, &second_point, &third_point, &fourth_point);
            }
            if (right_active != 0) {
                auto const first_point = place_with(frame_a, outer_x, height);
                auto const second_point = place_with(frame_a, inner_x, height);
                auto const third_point = place_with(frame_b, inner_x, height);
                auto const fourth_point = place_with(frame_b, outer_x, height);
                right_batch.append_quad(&first_point, &second_point, &third_point, &fourth_point);
            }
            if (last) {
                break;
            }
        }
    }
    if (frames.size() > 1) {
        run_frames();
    }
    left_batch.flush();
    right_batch.flush();
}

void SegmentMeshBuild::build_rail_struts() {
    std::array<RailSide, 4> rail_side{};
    std::array<SupportNode*, 4> top_previous{};
    std::array<float, 4> rail_x{};
    std::array<std::array<SupportNode*, 5>, 4> strut_previous{};
    std::uint32_t rail_count = 0;
    auto const left_missing = left_active ^ 1;
    auto const right_missing = right_active ^ 1;
    auto const step_x = catwalk->step_x;
    auto const step_width = catwalk->step_width;
    auto const double_railing = catwalk->double_railing;
    auto const center_floor_missing = static_cast<std::uint32_t>(!catwalk->center_floor);
    auto add_right_rails = true;
    std::uint32_t next_rail = 0;
    if ((left_active & 1) != 0) {
        rail_side[0] = RailSide::left;
        rail_x[0] = -static_cast<float>(step_x + step_width);
        if (double_railing && (right_missing | center_floor_missing) == 1) {
            rail_x[1] = -static_cast<float>(step_x);
            next_rail = 2;
        } else {
            next_rail = 1;
        }
        rail_count = next_rail;
        add_right_rails = (right_active & 1) != 0;
    } else if (right_active == 0) {
        return;
    }
    if (add_right_rails) {
        rail_side[next_rail] = RailSide::right;
        rail_x[next_rail] = static_cast<float>(step_x + step_width);
        rail_count = next_rail + 1;
        if (double_railing && (left_missing | center_floor_missing) == 1) {
            rail_x[next_rail + 1] = static_cast<float>(step_x);
            rail_count = next_rail + 2;
        }
    }
    auto const step_y = catwalk->step_y;
    std::uint32_t all_gentle = 1;
    if (count_even >= 0) {
        all_gentle = 0;
        engine::Matrix4x3rm<float> check_frame;
        for (std::int32_t index = 0;;) {
            auto const position = segment_boundary_position(index, count_even, track_length, length, start_distance, end_distance);
            track->structure_frame(spike_vertical, check_frame, nullptr, position);
            auto const forward_z = check_frame.rows[2][2];
            auto const horizontal = std::sqrt(check_frame.rows[0][2] * check_frame.rows[0][2] + forward_z * forward_z);
            auto const angle = std::fabs(std::atan2(-check_frame.rows[1][2], horizontal));
            if (angle >= FLAT_EDGE_THRESHOLD) {
                break;
            }
            all_gentle = static_cast<std::uint32_t>(index >= count_even);
            ++index;
            if (count_even + 1 == index) {
                break;
            }
        }
    }
    auto const strut_count = segment_count(SegmentRounding::nearest, length, 1.5);
    if (strut_count < 0) {
        return;
    }
    auto const flags_a = (beam_flags | slot_bits_one) | beam_flag_bit_29;
    auto const flags_b = (beam_flags | slot_bits_four) | beam_flag_bit_29 | SupportFlag::open_start_cap | SupportFlag::open_end_cap;
    auto const flags_c = (beam_base_flags | slot_bits_two) | beam_flag_bit_29 | SupportFlag::open_start_cap | SupportFlag::open_end_cap | SupportFlag::absolute_roll;
    auto const lifted = static_cast<double>(static_cast<float>(step_y)) + -RAIL_HEIGHT_FIRST;
    auto const strut_lower_y = static_cast<float>(lifted);
    auto const strut_upper_y = static_cast<float>(lifted + 1.0);
    auto const remainder_five = static_cast<std::uint32_t>(strut_count) % 5;
    auto const previous_count = strut_count - 1;
    std::int32_t index = 0;
    for (;;) {
        auto position = segment_boundary_position(index, strut_count, track_length, length, start_distance, end_distance);
        if (index == 0) {
            auto const closed_circuit = track->is_closed_circuit();
            position = advance_track_position(closed_circuit, false, track_length, position, STRUT_EDGE_SHIFT);
        } else if (index == strut_count) {
            auto const closed_circuit = track->is_closed_circuit();
            position = advance_track_position(closed_circuit, false, track_length, position, -STRUT_EDGE_SHIFT);
        }
        engine::Matrix4x3rm<float> strut_frame;
        track->structure_frame(spike_vertical, strut_frame, nullptr, position);
        std::uint32_t edge_flat = 0;
        if (index == 0 || index == strut_count) {
            auto const forward_z = strut_frame.rows[2][2];
            auto const horizontal = std::sqrt(strut_frame.rows[0][2] * strut_frame.rows[0][2] + forward_z * forward_z);
            auto const angle = std::fabs(std::atan2(-strut_frame.rows[1][2], horizontal));
            edge_flat = static_cast<std::uint32_t>(angle < FLAT_EDGE_THRESHOLD);
        }
        if (rail_count >= 1) {
            auto const mod_one = remainder_five == 1;
            auto const above_five = static_cast<std::uint32_t>(strut_count) > 5;
            auto const flat_top = all_gentle | edge_flat;
            auto const start_extension = index == 1 ? STRUT_EDGE_EXTENSION : 0.0f;
            auto const residue_zero = static_cast<std::uint32_t>(static_cast<std::uint32_t>(index) * 0xcccccccdu + 0x33333333u) < 0x33333333u;
            auto const end_extension = index == strut_count ? STRUT_EDGE_EXTENSION : 0.0f;
            auto const not_last = index != strut_count;
            auto const residue_flag = residue_zero && not_last;
            auto const guarded = (above_five && !residue_flag) && mod_one;
            auto const penultimate = guarded && index == previous_count;
            auto const marked = penultimate || residue_flag;
            auto const marked_bits = static_cast<std::uint32_t>(marked);
            auto const unmarked_bits = marked_bits ^ 1;
            for (std::uint32_t rail = 0; rail < rail_count; ++rail) {
                auto const x = rail_x[rail];
                auto const lower_point = place_with(strut_frame, x, strut_lower_y);
                engine::Vector3<float> upper_point;
                if ((flat_top & 1) != 0) {
                    upper_point = lower_point;
                    upper_point.y = upper_point.y + 1.0f;
                } else {
                    upper_point = place_with(strut_frame, x, strut_upper_y);
                }
                auto* const lower_node = add_node(lower_point, free_node_flags);
                auto* const upper_node = add_node(upper_point, free_node_flags);
                auto strut_flags = flags_c;
                auto* const strut_beam = supports->add_beam(lower_node, upper_node, 1, &strut_flags, 0.04f, 0.0f, 0.0f, handrails_color);
                for (std::size_t link = 0; link != 3; ++link) {
                    constexpr std::array<float, 3> FRACTIONS = {0.25f, 0.5f, 0.75f};
                    auto* const link_node = marker_node(strut_beam, FRACTIONS[link]);
                    if (strut_previous[rail][link] != nullptr) {
                        auto link_flags = flags_b;
                        supports->add_beam(strut_previous[rail][link], link_node, 1, &link_flags, 0.03f, 0.0f, 0.0f, handrails_color);
                    }
                    strut_previous[rail][link] = link_node;
                }
                if (top_previous[rail] != nullptr) {
                    auto top_flags = flags_a;
                    auto* const top_beam = supports->add_beam(top_previous[rail], upper_node, 1, &top_flags, 0.05f, 0.0f, 0.0f, handrails_color);
                    top_beam->start_extension = start_extension;
                    top_beam->end_extension = end_extension;
                }
                top_previous[rail] = upper_node;
                bool strut_flag;
                if (left_rail_lights != 0 && rail_side[rail] == RailSide::left) {
                    if (marked_bits == 0) {
                        continue;
                    }
                    strut_flag = true;
                } else {
                    if (right_rail_lights == 0) {
                        continue;
                    }
                    if ((rail_side[rail] != RailSide::right) || unmarked_bits != 0) {
                        continue;
                    }
                    strut_flag = false;
                }
                build_strut_object(strut_frame, lower_point, upper_point, strut_flag);
            }
        }
        auto const finished = index == strut_count;
        ++index;
        if (finished) {
            break;
        }
    }
}

void SegmentMeshBuild::build_strut_object(engine::Matrix4x3rm<float> const& strut_frame, engine::Vector3<float> const& lower_point,
                                          engine::Vector3<float> const& upper_point, bool strut_flag) {
    auto const delta_x = upper_point.x - lower_point.x;
    auto const delta_y = upper_point.y - lower_point.y;
    auto const delta_z = upper_point.z - lower_point.z;
    auto const squared_y = delta_y * delta_y;
    auto sum = delta_x * delta_x + squared_y;
    sum = delta_z * delta_z + sum;
    auto const strut_length = std::sqrt(sum);
    auto unit_x = 0.0f;
    auto unit_y = 0.0f;
    auto unit_z = 0.0f;
    if (!(strut_length < std::bit_cast<float>(0x34800000u))) {
        auto const inverse = 1.0f / strut_length;
        unit_x = delta_x * inverse;
        unit_y = delta_y * inverse;
        unit_z = delta_z * inverse;
    }
    auto const pulled_x = unit_x * STRUT_PULLBACK;
    auto const pulled_y = unit_y * STRUT_PULLBACK;
    auto const pulled_z = unit_z * STRUT_PULLBACK;
    engine::Vector3<float> const target = {upper_point.x - pulled_x, upper_point.y - pulled_y, upper_point.z - pulled_z};
    auto color = strut_flag ? (*rail_lights_colors)[0] : (*rail_lights_colors)[1];
    if (color == 0xff000000u) {
        color = 0xff010101u;
    }
    auto settings_copy = *settings;
    settings_copy.light_color = color;
    intern->build_catwalk_strut_object(job_state, &target, &strut_frame, strut_flag, &settings_copy, track, color);
}

void SegmentMeshBuild::begin() {
    coaster = intern->owner_coaster;
    supports = coaster->supports.get();
    track_style = coaster->style->track_style.get();
    auto const track_index = track->is_movable_branch() ? coaster->find_track_index(track) : -1;
    previous_cache_index = supports->current_cache_index;
    supports->current_cache_index = track_index;
    first_slot_bits = support_flags_from_properties(0);
    second_slot_bits = support_flags_from_properties(0);
    slot_bits_four = support_flags_from_lod(4);
    slot_bits_two = support_flags_from_lod(2);
    slot_bits_one = support_flags_from_lod(1);
    handrails_color = settings->handrails_color;
    catwalk_color = settings->catwalk_color;
    count = segment_count(SegmentRounding::nearest, length, 1.5);
    beam_flags = first_slot_bits | mesh_type_bits;
    beam_base_flags = second_slot_bits | mesh_type_bits;
    parity = static_cast<std::uint32_t>(count) & 1;
    count_even = static_cast<std::int32_t>(parity + static_cast<std::uint32_t>(count));
}

struct MeshBuildCleanup {
    SegmentMeshBuild& build;

    ~MeshBuildCleanup() {
        build.supports->current_cache_index = build.previous_cache_index;
    }
};
}

void build_segment_mesh(engine::JobState* job_state, CoasterIntern* intern, PathTable* table, Track const* track, SegmentMeshOption const* options,
                        CatwalkParameters const* catwalk, CoasterStyleSettings* settings, Segment* segment, double length, double start_distance,
                        double end_distance, std::array<std::uint32_t, 2> const* rail_lights_colors, TrackAttachmentCollection const* collection) {
    SegmentMeshBuild build = {.job_state = job_state,
                              .intern = intern,
                              .table = table,
                              .track = track,
                              .options = options,
                              .catwalk = catwalk,
                              .settings = settings,
                              .segment = segment,
                              .length = length,
                              .start_distance = start_distance,
                              .end_distance = end_distance,
                              .rail_lights_colors = rail_lights_colors,
                              .collection = collection,
                              .main_batch = SegmentQuadBatch(job_state, intern, table, track, SteelCatwalkSurface::catwalk_floor, settings, settings->catwalk_color,
                                                             settings->catwalk_color, false, 10, false)};
    if (!build.prepare()) {
        return;
    }
    build.begin();
    MeshBuildCleanup const cleanup{build};
    build.build_posts();
    if (((build.right_active | build.left_active) & 1) != 0) {
        auto const euro_flags = build.beam_flags | SupportFlag::open_start_cap | SupportFlag::open_end_cap;
        auto const ladder_flags = build.beam_base_flags | SupportFlag::absolute_roll;
        if (build.build_band_ladders()) {
            build.build_eurofighter_supports(euro_flags);
            build.build_box4d_supports(euro_flags, ladder_flags);
        }
    }
    build.build_center_floor();
    build.build_side_sheets();
    build.build_rail_struts();
    build.main_batch.flush();
}

namespace {
constexpr auto MINIMUM_LENGTH = 0x1p-22f;
}

void SegmentQuadBatch::append_ribbon_quad(engine::Vector3<float> const* start, engine::Vector3<float> const* end, float width) {
    auto const delta_x = end->x - start->x;
    auto const delta_y = end->y - start->y;
    auto const delta_z = end->z - start->z;
    auto const length = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
    engine::Vector3<float> direction;
    if (!(length < MINIMUM_LENGTH)) {
        auto const inverse = 1.0f / length;
        direction = {delta_x * inverse, delta_y * inverse, delta_z * inverse};
    }
    engine::Vector3<float> const up = {0.0f, 1.0f, 0.0f};
    engine::Vector3<float> side;
    engine::cross_dispatched(direction, up, side);
    auto const side_length = std::sqrt(side.x * side.x + side.y * side.y + side.z * side.z);
    if (!(side_length < MINIMUM_LENGTH)) {
        auto const inverse = 1.0f / side_length;
        side = {side.x * inverse, side.y * inverse, side.z * inverse};
    } else {
        side = {0.0f, 0.0f, 0.0f};
    }
    auto const half_width = width * 0.5f;
    auto const offset_x = half_width * side.x;
    auto const offset_y = half_width * side.y;
    auto const offset_z = half_width * side.z;
    engine::Vector3<float> const first = {start->x - offset_x, start->y - offset_y, start->z - offset_z};
    engine::Vector3<float> const second = {offset_x + start->x, offset_y + start->y, offset_z + start->z};
    engine::Vector3<float> const third = {offset_x + end->x, offset_y + end->y, offset_z + end->z};
    engine::Vector3<float> const fourth = {end->x - offset_x, end->y - offset_y, end->z - offset_z};
    append_quad(&first, &second, &third, &fourth);
}

void SegmentQuadBatch::build_entities() {
    std::uint64_t second_color = this->second_color;
    intern->build_segment_quad_entities(job_state, surface, table, track, &settings(), &quads, first_color, second_color, reflective, builds_occluder);
}

SegmentQuadBatch::SegmentQuadBatch(engine::JobState* batch_job_state, CoasterIntern* batch_intern, PathTable* batch_table, Track const* batch_track,
                                   SteelCatwalkSurface batch_surface, CoasterStyleSettings const* source_settings, std::uint64_t batch_first_color,
                                   std::uint64_t batch_second_color, bool batch_reflective, std::uint64_t batch_limit, bool batch_builds_occluder)
    : job_state(batch_job_state),
      intern(batch_intern),
      table(batch_table),
      track(batch_track),
      style_settings(*source_settings),
      quads{},
      limit(batch_limit),
      first_color(static_cast<std::uint32_t>(batch_first_color)),
      second_color(static_cast<std::uint32_t>(batch_second_color)),
      surface(batch_surface),
      reflective(batch_reflective),
      builds_occluder(batch_builds_occluder),
      quad_flags(SegmentQuadFlag::sides) {}

void SegmentQuadBatch::append_quad(engine::Vector3<float> const* first, engine::Vector3<float> const* second, engine::Vector3<float> const* third,
                                   engine::Vector3<float> const* fourth) {
    quads.push_back({.flags = {}, .computes_normals = true, .flat_bottom_normals = true});
    auto& quad = quads.back();
    quad.corners[0] = *first;
    quad.corners[1] = *second;
    quad.corners[2] = *third;
    quad.corners[3] = *fourth;
    quad.computes_normals = true;
    quad.triangle = false;
    quad.flags = quad_flags;
    quad.texture_coordinates = texture_coordinates;
    if (quads.size() < limit) {
        return;
    }
    if (quads.empty()) {
        return;
    }
    build_entities();
    quads.clear();
}

void SegmentQuadBatch::append_quad_with_normals(engine::Vector3<float> const* first, engine::Vector3<float> const* first_normal, engine::Vector3<float> const* second,
                                                engine::Vector3<float> const* second_normal, engine::Vector3<float> const* third,
                                                engine::Vector3<float> const* third_normal, engine::Vector3<float> const* fourth,
                                                engine::Vector3<float> const* fourth_normal, bool flat_bottom_normals) {
    quads.push_back({.flags = {}, .computes_normals = true, .flat_bottom_normals = true});
    auto& quad = quads.back();
    quad.corners[0] = *first;
    quad.corners[1] = *second;
    quad.corners[2] = *third;
    quad.corners[3] = *fourth;
    quad.normals[0] = *first_normal;
    quad.normals[1] = *second_normal;
    quad.normals[2] = *third_normal;
    quad.normals[3] = *fourth_normal;
    quad.computes_normals = false;
    quad.flat_bottom_normals = flat_bottom_normals;
    quad.triangle = false;
    quad.flags = quad_flags;
    quad.texture_coordinates = texture_coordinates;
    if (quads.size() < limit) {
        return;
    }
    if (quads.empty()) {
        return;
    }
    build_entities();
    quads.clear();
}

void SegmentQuadBatch::append_triangle(engine::Vector3<float> const* first, engine::Vector3<float> const* first_normal, engine::Vector3<float> const* second,
                                       engine::Vector3<float> const* second_normal, engine::Vector3<float> const* third, engine::Vector3<float> const* third_normal,
                                       bool flat_bottom_normals) {
    quads.push_back({.flags = {}, .computes_normals = true, .flat_bottom_normals = true});
    auto& quad = quads.back();
    quad.corners[0] = *first;
    quad.corners[1] = *second;
    quad.corners[2] = *third;
    quad.corners[3] = *third;
    quad.normals[0] = *first_normal;
    quad.normals[1] = *second_normal;
    quad.normals[2] = *third_normal;
    quad.normals[3] = *third_normal;
    quad.computes_normals = false;
    quad.flat_bottom_normals = flat_bottom_normals;
    quad.triangle = true;
    quad.flags = quad_flags;
    quad.texture_coordinates = texture_coordinates;
    if (quads.size() < limit) {
        return;
    }
    if (quads.empty()) {
        return;
    }
    build_entities();
    quads.clear();
}

void SegmentQuadBatch::flush() {
    if (quads.empty()) {
        return;
    }
    build_entities();
    quads.clear();
}

void SegmentQuadBatch::set_texture_coordinates(engine::Vector2<float> const* first, engine::Vector2<float> const* second, engine::Vector2<float> const* third,
                                               engine::Vector2<float> const* fourth) {
    texture_coordinates = {*first, *second, *third, *fourth};
}

void SegmentQuadBatch::set_edges(bool first_second, bool second_third, bool third_fourth, bool fourth_first) {
    quad_flags = with_flag(quad_flags, SegmentQuadFlag::edge_first_second, first_second);
    quad_flags = with_flag(quad_flags, SegmentQuadFlag::edge_second_third, second_third);
    quad_flags = with_flag(quad_flags, SegmentQuadFlag::edge_third_fourth, third_fourth);
    quad_flags = with_flag(quad_flags, SegmentQuadFlag::edge_fourth_first, fourth_first);
}

void SegmentQuadBatch::set_raised(bool enabled) {
    quad_flags = with_flag(quad_flags, SegmentQuadFlag::raised, enabled);
}

void SegmentQuadBatch::set_explicit_texture_coordinates(bool enabled) {
    quad_flags = with_flag(quad_flags, SegmentQuadFlag::explicit_texture_coordinates, enabled);
}

SegmentQuadBatch::~SegmentQuadBatch() = default;
}
