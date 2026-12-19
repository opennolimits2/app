#include "nolimits/wood_magic.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/wood_magic_implementation.hpp"

#include <array>

namespace nolimits {
namespace {
constexpr float SMALLEST_LENGTH = 0x1p-22f;
}

float WoodMagicTube::relative_beam_node_position(WoodMagicBeamNode const& beam_node, SupportBeam* beam, SupportNode* first, SupportNode* second,
                                                 SupportBeamFrames* frames) const {
    auto const position = beam_node.position_on_tube;
    auto const first_extension = profile.values[3];
    auto const second_extension = profile.values[4];
    switch (beam_node.position_type) {
    case WoodMagicBeamNodePosition::tube_fraction: {
        if (first_extension == 0.0f && second_extension == 0.0f) {
            return position;
        }
        auto const length = first->node_distance(second, frames);
        auto const scaled = position * length;
        auto const first_adjusted = first_extension != 0.0f ? first_extension : -0.0f;
        auto const length_with_first = length + first_adjusted;
        auto const start = scaled + first_adjusted;
        auto const second_adjusted = second_extension != 0.0f ? second_extension : -0.0f;
        auto const total = length_with_first + second_adjusted;
        if (start < 0.0f || total < SMALLEST_LENGTH) {
            return 0.0f;
        }
        if (start >= total) {
            return 1.0f;
        }
        return start / total;
    }
    case WoodMagicBeamNodePosition::meters_from_beam_end: {
        auto const length = beam->length();
        auto relative_position = 0.5f;
        if (length >= SMALLEST_LENGTH) {
            relative_position = (position + length) / length;
        }
        return WoodMagicImplementation::clamped_relative_position(relative_position);
    }
    case WoodMagicBeamNodePosition::meters_from_second_node: {
        auto const length = first->node_distance(second, frames);
        auto const length_with_first = length + first_extension;
        auto const total = second_extension + length_with_first;
        auto relative_position = 0.5f;
        if (total >= SMALLEST_LENGTH) {
            relative_position = ((position - second_extension) + total) / total;
        }
        return WoodMagicImplementation::clamped_relative_position(relative_position);
    }
    case WoodMagicBeamNodePosition::meters_from_beam_start: {
        auto const length = beam->length();
        auto const quotient = position / length;
        auto const relative_position = !(length >= SMALLEST_LENGTH) ? 0.5f : quotient;
        return WoodMagicImplementation::clamped_relative_position(relative_position);
    }
    case WoodMagicBeamNodePosition::meters_from_first_node: {
        auto const length = first->node_distance(second, frames);
        auto const length_with_first = length + first_extension;
        auto const total = length_with_first + second_extension;
        auto relative_position = 0.5f;
        if (total >= SMALLEST_LENGTH) {
            relative_position = (position + first_extension) / total;
        }
        return WoodMagicImplementation::clamped_relative_position(relative_position);
    }
    default:
        return position;
    }
}
}
