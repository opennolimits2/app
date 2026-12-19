#pragma once

#include <cstdint>

namespace nolimits {
enum class WoodenSupportBuildMode {
    disabled,
    preview_simple_quality,
    preview_high_quality,
    generate_final,
};

enum class WoodenSupportBuildStyle {
    simple,
    steeple,
    chapel,
    cathedral,
};

enum class WoodenBentSpacing {
    nine_feet = 0,
    six_and_a_quarter_feet = 1,
    four_and_a_half_feet = 2,
};

struct WoodenSupportOptions {
    WoodenSupportBuildMode build_mode = WoodenSupportBuildMode::disabled;
    WoodenSupportBuildStyle build_style = WoodenSupportBuildStyle::simple;
    WoodenBentSpacing bent_spacing = WoodenBentSpacing::nine_feet;
    bool clear_previous = true;
    bool left_handrails = true;
    bool right_handrails = true;
    bool left_catwalks = true;
    bool right_catwalks = true;
    bool left_wide_supports = true;
    bool right_wide_supports = true;
    bool enable_supports = true;
    bool collision_detection = true;
    bool ignore_water_level = false;
    bool style_defaults_pending = true;
};

}
