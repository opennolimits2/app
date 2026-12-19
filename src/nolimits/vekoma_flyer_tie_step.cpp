#include "nolimits/track_styles.hpp"

#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_style.hpp"

#include <cstdint>

namespace nolimits {

namespace {

constexpr std::int32_t FLANGE_COUNT = 12;
constexpr float FLANGE_SIDE = 0.22f;
constexpr float FLANGE_RADIUS = 0.2159f;
constexpr float FLANGE_INNER_RADIUS = 0.161925f;

BoltFlangeParameters flange_parameters() {
    return {.start_angle = engine::radians(90.0f),
            .bolt_size = 0.0f,
            .diameter_override = 0.1f,
            .reversed = false,
            .adds_wedge_heads = false,
            .places_bolts = true,
            .skips_plate = false,
            .sinks_into_tube = false,
            .low_render_layer = false,
            .overrides_diameter = false};
}

}

void TrackMeshContext::place_vekoma_flyer_flange_pair(double scaled_offset, std::int32_t pair_first, bool nut) {
    auto const place_side = [&](float side) {
        auto const offset = static_cast<float>(scaled_offset);
        auto* const material = output->main_material();
        auto const parameters = flange_parameters();
        if (nut) {
            place_nut_flange(FLANGE_COUNT, material, &parameters, side, offset, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
            return;
        }
        place_bolt_flange(FLANGE_COUNT, material, &parameters, side, offset, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
    };
    if (pair_first == 1) {
        place_side(-FLANGE_SIDE);
        place_side(FLANGE_SIDE);
        return;
    }
    place_side(0.0f);
}

}
