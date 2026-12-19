#include "nolimits/box_spine_settings.hpp"

#include "nolimits/box_spine_material.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/track_lod_materials.hpp"
#include "nolimits/track_segment_build_context.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint16_t second_variant_flag = 8;
}

engine::IntrusivePointer<engine::RefObject> BoxSpineSettings::spine_material(void* first_source, void* second_source, Track const* track,
                                                                         TrackSegmentBuildContext const* context, SpineMaterialSource source,
                                                                         std::uint16_t options) const {
    engine::IntrusivePointer<engine::RefObject> result;
    auto const& style_settings = context->settings();
    auto uses_unpainted_tie = false;
    std::int32_t color;
    if (source == SpineMaterialSource::tie) {
        color = style_settings.tie_color;
    } else if (source == SpineMaterialSource::rail) {
        color = style_settings.rail_color;
    } else if (source == SpineMaterialSource::unpainted_tie) {
        color = -1;
        uses_unpainted_tie = true;
    } else {
        color = style_settings.main_color;
    }
    auto* const track_style = track->coaster()->style->track_style.get();
    auto const fallback = track_style->pattern_texture(&style_settings, 0);
    auto const wear = style_settings.wear_type;
    if (uses_unpainted_tie) {
        std::uint16_t const flags = options;
        result = cached_unpainted_tie_material(second_source, first_source, &flags, wear);
        return result;
    }
    MaterialTexturePath texture;
    if (box_texture) {
        auto chosen = steel_box_spine_texture_path(wear, static_cast<std::uint32_t>(color));
        texture.assign(chosen);
    } else {
        auto chosen = steel_spine_texture_path(wear, static_cast<std::uint32_t>(color));
        texture.assign(chosen);
    }
    if (static_cast<std::uint8_t>(variant - 1) <= 1) {
        std::uint16_t const flags = variant == 2 ? static_cast<std::uint16_t>(options | second_variant_flag) : options;
        result = cached_file_material(second_source, first_source, fallback, &texture, &flags);
    } else {
        std::uint16_t const flags = options;
        result = cached_colored_material(second_source, first_source, texture.wear_index, texture.adjusted_color, &flags);
    }
    return result;
}
}
