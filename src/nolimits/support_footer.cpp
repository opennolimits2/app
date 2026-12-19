#include "nolimits/support_footer.hpp"

#include "engine/color.hpp"
#include "engine/game_object.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/creation_mesh_builder_scope.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/section.hpp"
#include "nolimits/support_beams_build.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_materials.hpp"
#include "nolimits/track_point.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
void apply_support_tint(engine::GameObject* object) {
    object->set_sky_light_factor(engine::srgb_to_linear(0.135f), true);
}

engine::IntrusivePointer<engine::RefObject> SupportFooterColor::spine_material(PathTable* table, engine::JobState* job_state, std::int32_t cap_mode) const {
    MaterialTexturePath texture;
    {
        auto chosen = tinted ? unpainted_tie_texture_path(wear_type) : steel_spine_texture_path(wear_type, color);
        texture.assign(chosen);
    }
    if (static_cast<std::uint32_t>(cap_mode - 1) > 1U) {
        std::uint16_t const material_flags = 0;
        return cached_colored_material(table, job_state, texture.wear_index, texture.adjusted_color, &material_flags);
    }
    std::uint16_t const material_flags = cap_mode == 2 ? 8 : 0;
    return cached_file_material(table, job_state, nullptr, &texture, &material_flags);
}
}
