#include "nolimits/section.hpp"

#include "nolimits/brake_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/device.hpp"
#include "nolimits/section_device_meshes.hpp"

namespace nolimits {
bool SegmentSettings::has_tunnel() const {
    return tunnel != TunnelType::none;
}

void SegmentSettings::apply_overrides(CoasterStyleSettings* target) const {
    if (overrides_main_color) {
        target->main_color = main_color;
    }
    if (overrides_rail_color) {
        target->rail_color = rail_color;
    }
    if (overrides_tie_color) {
        target->tie_color = tie_color;
    }
    if (overrides_spine_color_scheme) {
        target->spine_color_scheme = spine_color_scheme;
    }
    if (overrides_handrails_color) {
        target->handrails_color = handrails_color;
    }
    if (overrides_catwalk_color) {
        target->catwalk_color = catwalk_color;
    }
}

SegmentMeshOption SegmentSettings::right_catwalk_options() const {
    return right_rail_lights ? SegmentMeshOption::right_catwalk | SegmentMeshOption::right_rail_lights : SegmentMeshOption::right_catwalk;
}

SegmentMeshOption SegmentSettings::mesh_options() const {
    auto options = SegmentMeshOption{};
    if (left_catwalk) {
        options = left_rail_lights ? SegmentMeshOption::left_catwalk | SegmentMeshOption::left_rail_lights : SegmentMeshOption::left_catwalk;
    }
    if (right_catwalk) {
        options |= right_catwalk_options();
    }
    if (transparent_catwalks) {
        options |= SegmentMeshOption::transparent;
    }
    return options;
}
}
