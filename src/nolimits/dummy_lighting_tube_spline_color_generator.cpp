#include "nolimits/dummy_lighting_tube_spline_color_generator.hpp"

#include "engine/waveform.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/track_position.hpp"

#include <cstdint>

namespace nolimits {
std::int32_t DummyLightingTubeSplineColorGenerator::has_angle_colors() const {
    return 0;
}

std::int32_t DummyLightingTubeSplineColorGenerator::color(NLCoaster*, Track*, engine::Matrix4x3rm<float>* frame, double, double, double,
                                                            double angle) const {
    auto const radians = static_cast<float>(angle);
    auto const sine = engine::sine_from_table(radians);
    auto const cosine = engine::cosine_from_table(radians);
    engine::Vector3<float> const direction = {.x = sine, .y = cosine, .z = 0.0f};
    auto const normal = frame->rotate_vector(direction);
    return static_cast<std::int32_t>(lit_edit_color(0xffb4b4b4, &normal));
}
}
