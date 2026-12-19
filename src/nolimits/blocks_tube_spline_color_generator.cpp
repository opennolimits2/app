#include "nolimits/blocks_tube_spline_color_generator.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/noise.hpp"
#include "engine/waveform.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/comb_spline.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/track_position.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t BLOCK_PALETTE_SIZE = 8;

constexpr std::array<std::uint32_t, 8> BLOCK_PALETTE = {0xff0000ff, 0xff00ff00, 0xffff0000, 0xff00ffff, 0xffffff00, 0xffff00ff, 0xff7f7f7f, 0xff007fff};
}

std::int32_t BlocksTubeSplineColorGenerator::has_angle_colors() const {
    return 1;
}

std::int32_t BlocksTubeSplineColorGenerator::color(NLCoaster* coaster, Track* track, engine::Matrix4x3rm<float>*, double, double position, double,
                                                     double) const {
    auto const* const system = coaster->block_system.get();
    if (system == nullptr) {
        return -0x1000000;
    }
    NLTrackPos track_position;
    track_position.assign(track->step_coord_from_distance(TrackTrace::heartline, position), *track);
    auto const block_count = static_cast<std::int32_t>(coaster->block_nodes.size());
    if (block_count < 1) {
        return -0x1000000;
    }
    auto const limit = static_cast<std::uint32_t>(coaster->block_nodes.size());
    for (std::size_t index = 0; index != limit; ++index) {
        ASSERT_VECTOR_INDEX(index, coaster->block_nodes.size());
        if (!system->position_in_block(coaster->block_nodes[index], track_position)) {
            continue;
        }
        auto const block_index = static_cast<std::uint32_t>(index);
        if (block_index < static_cast<std::uint32_t>(BLOCK_PALETTE_SIZE)) {
            return static_cast<std::int32_t>(BLOCK_PALETTE[block_index]);
        }
        auto const red_noise = engine::integer_noise(static_cast<std::int32_t>(block_index));
        auto const green_noise = engine::integer_noise(static_cast<std::int32_t>(block_index * 3 + 7));
        auto const blue_noise = engine::integer_noise(static_cast<std::int32_t>(block_index * 11 + 13));
        auto const red_half = red_noise * 0.5f;
        auto const green_half = green_noise * 0.5f;
        auto const blue_half = blue_noise * 0.5f;
        auto const red = red_half + 0.5f;
        auto const green = green_half + 0.5f;
        auto const blue = blue_half + 0.5f;
        engine::PackedColor packed;
        packed.set_red_fraction(red);
        packed.set_green_fraction(green);
        packed.set_blue_fraction(blue);
        packed.set_alpha(0xff);
        return static_cast<std::int32_t>(packed.channels);
    }
    return -0x1000000;
}
}
