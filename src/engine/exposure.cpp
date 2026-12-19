#include "engine/exposure.hpp"
#include "engine/engine_initialization.hpp"

#include "engine/engine.hpp"
#include "engine/scalar_math.hpp"

#include <cmath>
#include <cstdint>

namespace engine {
namespace {
constexpr auto BRIGHTEST_EXPOSURE = 2.5f;
}

void reset_post_processing_parameters() {
    fade_amount = 0;
    exposure_value() = 1;
    desaturation = 0;
    brightness() = 1;
    contrast = 0;
    sharpness = 0;
    color_balance() = {.x = 1, .y = 1, .z = 1};
    fade_active = false;
}

void set_fade_amount(float amount) {
    auto const clamped = amount > 0 ? std::fmin(amount, 1.0f) : 0.0f;
    fade_amount = clamped;
    fade_active = clamped > 0;
    auto const ramp = clamped * 4.0f;
    vignette_strength = ramp > 0 ? std::fmin(ramp, 1.0f) : 0.0f;
    vignette_radius() = fade_mix_base() * (1.0f - clamped) + clamped * fade_mix_target();
}

void set_exposure(float value) {
    exposure_value() = value;
}

void reset_exposure_adaptation() {
    auto& adaptation = exposure_adaptation();
    adaptation.level = -1;
    adaptation.elapsed = 0;
    exposure_value() = 1;
}

void update_exposure_adaptation(double scene_luminance) {
    auto& adaptation = exposure_adaptation();
    auto const elapsed = engine_time().frame_duration + adaptation.elapsed;
    adaptation.elapsed = elapsed;
    if (!(elapsed >= 0x1p-22)) {
        return;
    }
    auto const difference = 0.18f - static_cast<float>(scene_luminance);
    auto const rate = !(difference >= 0) ? 3.2f : 2.5f;
    auto const step = difference * static_cast<float>(elapsed);
    auto const settled = difference * 0.0f;
    auto const level = step * rate + adaptation.level;
    auto const clamped = !(level <= -1) ? propagating_minimum(level, 1) : -1.0f;
    adaptation.level = clamped;
    auto const target = settled + clamped;
    auto const limited = target > -1 ? std::fmin(target, 1.0f) : -1.0f;
    auto const blend = limited * 0.5f + 0.5f;
    auto const remaining = 1 - blend;
    auto const boosted = blend * BRIGHTEST_EXPOSURE;
    adaptation.elapsed = 0;
    exposure_value() = remaining + boosted;
}

float minimum_exposure() {
    return 1;
}

float maximum_exposure() {
    return BRIGHTEST_EXPOSURE;
}

float exposure() {
    return exposure_value();
}

ExposureAdaptation& exposure_adaptation() {
    static ExposureAdaptation adaptation;
    return adaptation;
}

std::uint8_t& automatic_exposure_iris() {
    static std::uint8_t enabled = 1;
    return enabled;
}

float& exposure_value() {
    static float value = 1.0f;
    return value;
}

float& brightness() {
    static float value = 1.0f;
    return value;
}

float& bloom_amount() {
    static float amount = 1.0f;
    return amount;
}

float& vignette_radius() {
    static float radius = 0.0f;
    return radius;
}

Vector3<float>& color_balance() {
    static Vector3<float> balance = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    return balance;
}

float& fade_mix_base() {
    static float mix = 1.3f;
    return mix;
}

float& fade_mix_target() {
    static float mix = 0.3f;
    return mix;
}
}
