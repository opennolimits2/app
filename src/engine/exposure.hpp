#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct ExposureAdaptation {
    float level = 0;
    double elapsed = 0;
};

ExposureAdaptation& exposure_adaptation();
float& exposure_value();
inline float fade_amount = 0.0f;
inline float desaturation = 0.0f;
inline float contrast = 0.0f;
inline float sharpness = 0.0f;
float& bloom_amount();
inline float vignette_strength = 0.0f;
Vector3<float>& color_balance();
inline bool fade_active = false;
std::uint8_t& automatic_exposure_iris();
float& fade_mix_base();
float& fade_mix_target();

void reset_post_processing_parameters();
void set_fade_amount(float amount);

void set_exposure(float value);
void reset_exposure_adaptation();
void update_exposure_adaptation(double scene_luminance);
float minimum_exposure();
float maximum_exposure();
float exposure();

float& vignette_radius();

float& brightness();

}
