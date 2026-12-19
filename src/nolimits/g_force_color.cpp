#include "nolimits/g_force_color.hpp"

#include "engine/color.hpp"
#include "nolimits/settings.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {

namespace {

constexpr float MINIMUM_RANGE = 0x1p-22f;

std::uint32_t interpolated_color(std::uint32_t from, std::uint32_t to, float factor) {
    engine::PackedColor result;
    result.set_interpolated(from, to, factor, true);
    return result.channels;
}

float double_factor(double g_force, float lower, float range) {
    if (!(range >= MINIMUM_RANGE)) {
        return 0.0f;
    }
    return static_cast<float>((g_force - static_cast<double>(lower)) / static_cast<double>(range));
}

float float_factor(float magnitude, float lower, float range) {
    if (!(range >= MINIMUM_RANGE)) {
        return 0.0f;
    }
    return (magnitude - lower) / range;
}

}

std::uint32_t vertical_g_force_color(double g_force) {
    auto const* const current = settings();
    auto const red_limit = current->positive_vertical_g_force_red_limit;
    if (static_cast<double>(red_limit) <= g_force) {
        return 0xff0000ff;
    }
    auto const yellow_limit = current->positive_vertical_g_force_yellow_limit;
    auto const smooth = current->smooth_g_force_colors;
    if (static_cast<double>(yellow_limit) <= g_force) {
        if (!smooth) {
            return 0xff00ffff;
        }
        return interpolated_color(0xff00ffff, 0xff0000ff, double_factor(g_force, yellow_limit, red_limit - yellow_limit));
    }
    auto const green_limit = current->positive_vertical_g_force_green_limit;
    if (static_cast<double>(green_limit) <= g_force) {
        if (!smooth) {
            return 0xff00ff00;
        }
        return interpolated_color(0xff00ff00, 0xff00ffff, double_factor(g_force, green_limit, yellow_limit - green_limit));
    }
    auto const negative_green_limit = current->negative_vertical_g_force_green_limit;
    if (static_cast<double>(negative_green_limit) <= g_force) {
        return 0xff00ff00;
    }
    auto const negative_yellow_limit = current->negative_vertical_g_force_yellow_limit;
    if (static_cast<double>(negative_yellow_limit) < g_force) {
        if (!smooth) {
            return 0xff00ff00;
        }
        return interpolated_color(0xff00ffff, 0xff00ff00,
                                  double_factor(g_force, negative_yellow_limit, negative_green_limit - negative_yellow_limit));
    }
    auto const negative_red_limit = current->negative_vertical_g_force_red_limit;
    if (static_cast<double>(negative_red_limit) < g_force) {
        if (!smooth) {
            return 0xff00ffff;
        }
        return interpolated_color(0xff0000ff, 0xff00ffff,
                                  double_factor(g_force, negative_red_limit, negative_yellow_limit - negative_red_limit));
    }
    return 0xff0000ff;
}

std::uint32_t lateral_g_force_color(double g_force) {
    auto const* const current = settings();
    auto const magnitude = std::fabs(static_cast<float>(g_force));
    auto const red_limit = current->lateral_g_force_red_limit;
    if (magnitude >= red_limit) {
        return 0xff0000ff;
    }
    auto const yellow_limit = current->lateral_g_force_yellow_limit;
    auto const smooth = current->smooth_g_force_colors;
    if (magnitude >= yellow_limit) {
        if (!smooth) {
            return 0xff00ffff;
        }
        return interpolated_color(0xff00ffff, 0xff0000ff, float_factor(magnitude, yellow_limit, red_limit - yellow_limit));
    }
    auto const green_limit = current->lateral_g_force_green_limit;
    if (magnitude >= green_limit && smooth) {
        return interpolated_color(0xff00ff00, 0xff00ffff, float_factor(magnitude, green_limit, yellow_limit - green_limit));
    }
    return 0xff00ff00;
}

}
