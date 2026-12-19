#include "nolimits/final_render_support_tube.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/runtime_exception.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {
float normalized_cross(engine::Vector3<float>& result, engine::Vector3<float> const& first, engine::Vector3<float> const& second) {
    engine::cross_dispatched(first, second, result);
    auto const length = std::sqrt(result.x * result.x + result.y * result.y + result.z * result.z);
    if (!(length >= 0x1p-22f)) {
        result.x = 0;
        result.y = 0;
        result.z = 0;
        return 0;
    }
    auto const inverse = 1.0f / length;
    result.x = result.x * inverse;
    result.y = result.y * inverse;
    result.z = result.z * inverse;
    return length;
}

namespace {
constexpr auto FLANGE_RATIO = 0.1071428f;

float scaled_smaller(float width, float height, float ratio) {
    auto const smaller = height < width ? height : width;
    return smaller * ratio;
}

bool within_tolerance(float first, float second) {
    auto const difference = std::fabs(first - second);
    auto const smaller = second < first ? second : first;
    return difference <= smaller * 0.01f;
}

SupportNode const* far_node(SupportBeam const* beam, SupportNode const* node) {
    if (beam->start_node == node) {
        return beam->end_node;
    }
    return beam->start_node;
}
}

float hollow_profile_wall_thickness(float width, float height) {
    return scaled_smaller(width, height, 0.08f);
}

float i_profile_flange_thickness(float width, float height) {
    return scaled_smaller(width, height, FLANGE_RATIO);
}

float h_profile_flange_thickness(float width, float height) {
    return scaled_smaller(width, height, FLANGE_RATIO);
}

bool beam_attachment_frame(SupportBeam const* beam, engine::Matrix4x3rm<float>& frame, float relative_position) {
    auto inset = 0.0f;
    switch (beam->type) {
    case BeamType::l_beam:
    case BeamType::c_beam:
        {
            auto const width = beam->size.x;
            auto const thickness = FLANGE_RATIO * (beam->size.y < width ? beam->size.y : width);
            inset = static_cast<float>(static_cast<double>(width) * -0.5 + static_cast<double>(thickness));
        }
        break;
    case BeamType::box_beam:
    case BeamType::wooden_beam:
        inset = beam->size.x * 0.5f;
        break;
    default:
        return false;
    }
    SupportBeamFrames frames;
    beam->frame_at(relative_position, frame, &frames);
    frame.translate_locally(inset, 0, 0);
    frame.rotate_locally_around_z(-1.5707964f);
    return true;
}

bool beams_joinable(SupportNode const* node, SupportBeam const* first, SupportBeam const* second) {
    auto const first_extension = first->start_node == node ? first->start_extension : first->end_extension;
    if (first_extension != 0) {
        return false;
    }
    auto const second_extension = second->start_node == node ? second->start_extension : second->end_extension;
    if (second_extension != 0) {
        return false;
    }
    switch (first->type) {
    case BeamType::pipe:
    case BeamType::steel_cable: {
        if (second->type != first->type) {
            return false;
        }
        auto const first_diameter = first->diameter();
        auto const second_diameter = second->diameter();
        if (first_diameter == 0) {
            return false;
        }
        return within_tolerance(first_diameter, second_diameter);
    }
    case BeamType::looping_box_beam:
        return second->type == BeamType::looping_box_beam;
    case BeamType::l_beam:
    case BeamType::i_beam:
    case BeamType::box_beam:
    case BeamType::wooden_beam:
    case BeamType::c_beam:
    case BeamType::rounded_hollow_beam:
    case BeamType::hollow_beam: {
        if (second->type != first->type) {
            return false;
        }
        auto const first_dimensions = first->dimensions();
        auto const second_dimensions = second->dimensions();
        auto const same_width = within_tolerance(first_dimensions.x, second_dimensions.x);
        auto const same_height = within_tolerance(first_dimensions.y, second_dimensions.y);
        return same_width && same_height;
    }
    case BeamType::wooden_catwalk:
    case BeamType::steel_spine:
        if (second->type != BeamType::steel_spine && second->type != BeamType::wooden_catwalk) {
            return false;
        }
        if (first->start_node == node) {
            if (second->start_node == node) {
                return within_tolerance(first->size.x, second->size.x);
            }
            ASSERT(second->end_node == node);
            return within_tolerance(first->size.x, second->size.y);
        }
        ASSERT(first->end_node == node);
        if (second->start_node == node) {
            return within_tolerance(first->size.y, second->size.x);
        }
        ASSERT(second->end_node == node);
        return within_tolerance(first->size.y, second->size.y);
    default:
        return false;
    }
}

SupportBeam* Supports::best_continuing_beam(SupportBeam const* beam, SupportNode const* node) const {
    if (!attached_beams_cache_valid) {
        engine::throw_runtime_exception("Beam cache not valid");
    }
    if (beam->offset.x != 0 || beam->start_height_offset != 0 || beam->end_height_offset != 0) {
        return nullptr;
    }
    auto const count = node->attached_beam_count();
    SupportBeam* best = nullptr;
    auto best_angle = -1.0f;
    auto has_direction = false;
    engine::Vector3<float> direction;
    for (auto index = 0; index < count; ++index) {
        auto* const other = node->attached_beam(index);
        if (other == beam) {
            continue;
        }
        ASSERT(other->start_node == node || other->end_node == node);
        if (!beams_joinable(node, other, beam)) {
            continue;
        }
        auto const* const other_far_node = far_node(other, node);
        SupportBeamFrames frames;
        auto const node_position = node->position(&frames);
        auto const other_far_position = other_far_node->position(&frames);
        auto const other_direction = engine::normalized(node_position - other_far_position);
        if (!has_direction) {
            auto const* const beam_far_node = far_node(beam, node);
            auto const near_position = node->position(&frames);
            auto const beam_far_position = beam_far_node->position(&frames);
            direction = engine::normalized(near_position - beam_far_position);
            has_direction = true;
        }
        auto const angle = std::fabs(static_cast<float>(engine::angle_between(direction, other_direction, true)));
        if (angle > best_angle) {
            best_angle = angle;
            best = other;
        }
    }
    return best;
}

bool SupportNodeMainBeam::select_from(SupportNode const* node) {
    beam = nullptr;
    direction = {};
    size = 0;
    rectangular = false;
    auto const count = node->attached_beam_count();
    auto best_area = 0.0f;
    for (auto index = 0; index < count; ++index) {
        auto* const candidate = node->attached_beam(index);
        std::uint8_t candidate_rectangular = false;
        auto area = 0.0f;
        auto candidate_size = 0.0f;
        switch (candidate->type) {
        case BeamType::looping_box_beam:
        case BeamType::l_beam:
        case BeamType::i_beam:
        case BeamType::box_beam:
        case BeamType::wooden_beam:
        case BeamType::c_beam:
        case BeamType::rounded_hollow_beam:
        case BeamType::hollow_beam: {
            auto const width = candidate->dimensions().x;
            auto const height = candidate->dimensions().y;
            candidate_size = width < height ? height : width;
            area = width * height;
            candidate_rectangular = 1;
            break;
        }
        case BeamType::pipe:
        case BeamType::steel_cable: {
            candidate_size = candidate->diameter();
            auto const radius = candidate_size * 0.5f;
            area = radius * radius * 3.1415927f;
            break;
        }
        default:
            break;
        }
        if (area <= best_area) {
            continue;
        }
        size = candidate_size;
        beam = candidate;
        rectangular = candidate_rectangular;
        auto const* const other = far_node(candidate, node);
        SupportBeamFrames frames;
        auto const other_position = other->position(&frames);
        auto const node_position = node->position(&frames);
        direction = other_position - node_position;
        best_area = area;
    }
    if (beam != nullptr) {
        direction = engine::normalized(direction);
    }
    return beam != nullptr;
}

namespace {
constexpr auto SMALL_LENGTH = 0x1p-22f;
constexpr auto RAIL_BEND_LIMIT = 1.3089969389957472;
constexpr auto THREE_BEAM_BEND_LIMIT = 1.3089969f;

bool has_offsets(SupportBeam const* beam) {
    return beam->offset.x != 0 || beam->start_height_offset != 0 || beam->end_height_offset != 0;
}

engine::Vector3<float> raw_signed_difference(SupportBeam const* beam, SupportNode const* node, bool toward_node) {
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    engine::Vector3<float> raw_start;
    engine::Vector3<float> raw_end;
    SupportBeamFrames frames;
    beam->end_positions(start, end, &frames, &raw_start, &raw_end);
    auto const difference = raw_end - raw_start;
    auto const at_start = beam->start_node == node;
    return at_start != toward_node ? difference : negated(difference);
}

engine::Vector3<float> continuation_direction_from(SupportBeam const* beam, SupportNode const* node, bool tapered_pair, bool toward_node) {
    auto signed_difference = raw_signed_difference(beam, node, toward_node);
    if (tapered_pair) {
        signed_difference.y = 0;
    }
    return engine::normalized(signed_difference);
}

void rail_joint(SupportBeam const* beam, SupportNode const* node, SupportRailNode const* rail_node, float* bend_angle,
                engine::Vector3<float>* bend_axis) {
    auto const signed_difference = raw_signed_difference(beam, node, false);
    auto const direction = engine::normalized(signed_difference);
    auto rail_direction = rail_node->secondary_position;
    if (rail_direction.x == 0 && rail_direction.y == 0 && rail_direction.z == 0) {
        return;
    }
    if (engine::dot(signed_difference, rail_direction) < 0) {
        rail_direction = negated(rail_direction);
    }
    engine::Vector3<float> axis;
    if (!(normalized_cross(axis, direction, rail_direction) >= SMALL_LENGTH)) {
        return;
    }
    auto const angle = static_cast<float>(engine::angle_between(direction, rail_direction, true));
    if (!(static_cast<double>(std::fabs(angle)) <= RAIL_BEND_LIMIT)) {
        return;
    }
    *bend_angle = angle;
    *bend_axis = axis;
}

}

void Supports::continuation_joint(SupportBeam const* beam, SupportBeam const* continuation, SupportNode const* node, BeamType type,
                                    bool* cap, float* bend_angle, engine::Vector3<float>* bend_axis, bool* rounded_joint) const {
    auto tapered_pair = false;
    if (beam->type == BeamType::steel_spine || beam->type == BeamType::wooden_catwalk) {
        tapered_pair = continuation->type == BeamType::steel_spine || continuation->type == BeamType::wooden_catwalk;
    }
    auto const direction = continuation_direction_from(beam, node, tapered_pair, false);
    auto const continuation_direction = continuation_direction_from(continuation, node, tapered_pair, true);
    engine::Vector3<float> axis;
    if (!(normalized_cross(axis, direction, continuation_direction) >= SMALL_LENGTH)) {
        return;
    }
    auto const angle = static_cast<float>(engine::angle_between(direction, continuation_direction, true));
    auto const half_angle = angle * 0.5f;
    if (!(static_cast<double>(std::fabs(half_angle)) <= 1.5533430342749532)) {
        return;
    }
    *bend_angle = half_angle;
    *bend_axis = axis;
    if (tapered_pair) {
        *cap = false;
        return;
    }
    auto const round = type == BeamType::pipe || type == BeamType::steel_cable;
    if (!(joint_angle_limit < static_cast<double>(std::fabs(angle)))) {
        if (round) {
            *cap = false;
        }
        return;
    }
    if (round) {
        *cap = beam->beam_number < continuation->beam_number;
    }
    *rounded_joint = true;
}

namespace {

engine::Vector3<float> attached_direction(SupportBeam const* beam, SupportNode const* node) {
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    SupportBeamFrames frames;
    beam->end_positions(start, end, &frames, nullptr, nullptr);
    auto const direction = engine::normalized(end - start);
    if (beam->start_node == node) {
        return negated(direction);
    }
    return direction;
}

engine::Vector3<float> inward_direction(SupportBeam const* beam, SupportNode const* node) {
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    SupportBeamFrames frames;
    beam->end_positions(start, end, &frames, nullptr, nullptr);
    auto const difference = end - start;
    return engine::normalized(beam->start_node == node ? negated(difference) : difference);
}

bool three_beam_joint(SupportBeam const* beam, SupportNode const* node, float* bend_angle, engine::Vector3<float>* bend_axis) {
    if (node->attached_beam_count() != 3) {
        return false;
    }
    auto const* const first_attached = node->attached_beam(0);
    auto const* const second_attached = node->attached_beam(1);
    auto const* const third_attached = node->attached_beam(2);
    auto const* const other_after_first = second_attached == beam ? third_attached : second_attached;
    auto const* const first = first_attached == beam ? third_attached : first_attached;
    auto const* const second = first_attached == beam ? second_attached : other_after_first;
    if (!beams_joinable(node, first, second)) {
        return false;
    }
    auto const direction = inward_direction(beam, node);
    auto const first_direction = attached_direction(first, node);
    auto const second_direction = attached_direction(second, node);
    auto const sum = first_direction + second_direction;
    auto const sum_length = engine::length(sum);
    if (!(sum_length < SMALL_LENGTH) && !(sum_length <= 0.5f)) {
        auto bisector = sum * (1 / sum_length);
        if (engine::dot(direction, bisector) < 0) {
            bisector = negated(bisector);
        }
        engine::Vector3<float> axis;
        if (!(normalized_cross(axis, direction, bisector) >= SMALL_LENGTH)) {
            return false;
        }
        auto const angle = static_cast<float>(engine::angle_between(direction, bisector, true));
        if (!(std::fabs(angle) <= THREE_BEAM_BEND_LIMIT)) {
            return false;
        }
        *bend_angle = angle;
        *bend_axis = axis;
        return true;
    }
    auto const spread = first_direction - second_direction;
    auto const spread_length = engine::length(spread);
    if (spread_length < SMALL_LENGTH) {
        return false;
    }
    auto const spread_direction = spread * (1 / spread_length);
    if (!(spread_length >= SMALL_LENGTH)) {
        return false;
    }
    engine::Vector3<float> axis;
    if (!(normalized_cross(axis, direction, spread_direction) >= SMALL_LENGTH)) {
        return false;
    }
    engine::Vector3<float> perpendicular;
    if (!(normalized_cross(perpendicular, spread_direction, axis) >= SMALL_LENGTH)) {
        return false;
    }
    auto const angle = static_cast<float>(engine::angle_between(direction, perpendicular, true));
    if (!(engine::dot(direction, spread_direction) <= 0)) {
        axis = negated(axis);
    }
    if (!(std::fabs(angle) <= THREE_BEAM_BEND_LIMIT)) {
        return false;
    }
    *bend_angle = angle;
    *bend_axis = axis;
    return true;
}

void beam_node_joint(SupportBeam const* beam, SupportNode const* node, float* bend_angle, engine::Vector3<float>* bend_axis) {
    auto const* const beam_node = node->query_as_beam_node();
    if (beam_node == nullptr || has_offsets(beam)) {
        return;
    }
    engine::Vector3<float> owner_start;
    engine::Vector3<float> owner_end;
    SupportBeamFrames frames;
    beam_node->owner_beam->end_positions(owner_start, owner_end, &frames, nullptr, nullptr);
    auto const owner_direction = engine::normalized(owner_end - owner_start);
    auto const direction = inward_direction(beam, node);
    engine::Vector3<float> axis;
    if (!(normalized_cross(axis, direction, owner_direction) >= SMALL_LENGTH)) {
        return;
    }
    auto const angle = static_cast<float>(engine::angle_between(direction, owner_direction, true)) + -1.5707964f;
    if (!(static_cast<double>(std::fabs(angle)) <= RAIL_BEND_LIMIT)) {
        return;
    }
    *bend_angle = angle;
    *bend_axis = axis;
}
}

void beam_joint(Supports const* supports, SupportBeam const* beam, SupportNode const* node, bool* cap, float* bend_angle,
                engine::Vector3<float>* bend_axis, bool* rounded_joint) {
    auto const* const beam_start = beam->start_node;
    auto const type = beam->type;
    *bend_angle = 0;
    *bend_axis = {};
    *cap = true;
    *rounded_joint = false;
    auto extension = 0.0f;
    if (beam_start == node) {
        extension = beam->start_extension;
        if (extension > 0) {
            return;
        }
    } else {
        extension = beam->end_extension;
        if (!(extension <= 0)) {
            return;
        }
    }
    auto const shortened = extension < 0;
    auto const* const rail_node = node->query_as_rail_node();
    if (node->query_as_footer_node() != nullptr) {
        if (shortened || has_offsets(beam)) {
            return;
        }
        auto const direction = engine::normalized(raw_signed_difference(beam, node, false));
        engine::Vector3<float> const up = {.x = 0, .y = 1, .z = 0};
        auto const angle = static_cast<float>(engine::angle_between(direction, up, true));
        if (!(static_cast<double>(std::fabs(angle)) <= 0.7853981633974483)) {
            return;
        }
        *cap = false;
        engine::Vector3<float> axis;
        if (!(normalized_cross(axis, direction, up) >= SMALL_LENGTH)) {
            return;
        }
        *bend_angle = angle;
        *bend_axis = axis;
        return;
    }
    if (rail_node != nullptr && !rail_node->ignores_rail_direction) {
        if (shortened || has_offsets(beam)) {
            return;
        }
        rail_joint(beam, node, rail_node, bend_angle, bend_axis);
        return;
    }
    if (!shortened) {
        auto const* const continuation = supports->best_continuing_beam(beam, node);
        if (continuation != nullptr && supports->best_continuing_beam(continuation, node) == beam) {
            supports->continuation_joint(beam, continuation, node, type, cap, bend_angle, bend_axis, rounded_joint);
            return;
        }
        if (three_beam_joint(beam, node, bend_angle, bend_axis)) {
            return;
        }
    }
    beam_node_joint(beam, node, bend_angle, bend_axis);
}

}
