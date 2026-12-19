#include "nolimits/main_application.hpp"

#include "engine/exposure.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context_lock.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {

namespace {

constexpr std::array<float, 5> LEVEL_OF_DETAIL_DISTANCE_LEVELS = {4.0f, 2.4f, 1.0f, 0.66f, 0.35f};
constexpr std::array<std::int32_t, 3> TEXTURE_RESOLUTION_REDUCTION_LEVELS = {8, 4, 2};
constexpr std::array<std::int32_t, 3> TEXTURE_RESOLUTION_LIMIT_LEVELS = {32, 64, 128};
constexpr std::int32_t MAXIMUM_TEXTURE_FILTER_LIMIT = 255;
}

std::array<float, 5> const& level_of_detail_distances() {
    return LEVEL_OF_DETAIL_DISTANCE_LEVELS;
}

std::array<std::int32_t, 3> const& texture_resolution_reductions() {
    return TEXTURE_RESOLUTION_REDUCTION_LEVELS;
}

std::array<std::int32_t, 3> const& texture_resolution_limits() {
    return TEXTURE_RESOLUTION_LIMIT_LEVELS;
}

void apply_unit_system() {
    if ((unit_system()->imperial != 0) == settings()->imperial_units) {
        return;
    }
    unit_system().reset();
    unit_system() = create_unit_system(settings()->imperial_units);
}

std::int32_t maximum_texture_filter() {
    std::int32_t anisotropy = 0;
    engine::Renderer::instance()->get_integer(engine::RendererInteger::maximum_anisotropy, &anisotropy);
    return std::max(std::min(anisotropy, MAXIMUM_TEXTURE_FILTER_LIMIT), 1);
}

void set_vignette(float strength, float radius) {
    engine::fade_mix_base() = strength;
    engine::fade_mix_target() = radius;
    engine::vignette_radius() = strength * (1.0f - engine::fade_amount) + engine::fade_amount * radius;
}

void apply_virtual_reality_vignette() {
    auto const size = settings()->vr_vignette_size;
    auto vignette = 0.0f;
    if (size != 0) {
        auto const fraction = static_cast<float>(static_cast<std::int32_t>(size) - 1) / 9.0f;
        vignette = fraction > 0.0f ? std::fmin(fraction, 1.0f) : 0.0f;
    }
    auto const scaled = vignette * 0.35f;
    set_vignette(1.3f, (1.0f - vignette) * 0.65f + scaled);
}

float& level_of_detail_distance() {
    static float distance = 1;
    return distance;
}

}
