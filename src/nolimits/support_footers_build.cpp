#include "nolimits/coaster.hpp"

#include "engine/color.hpp"
#include "engine/game_object.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/game_object_registration_target.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
constexpr auto footer_large_flag = static_cast<SupportFlag>(0x4000000);
constexpr std::uint32_t SMALL_FOOTER_SIZE = 0x1000;
constexpr std::uint32_t LARGE_FOOTER_SIZE = 0x10000;
}

void build_support_footer(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                          CoasterStyleSettings* style_settings, SupportFooterNode* footer) {
    if (!footer->above_ground) {
        return;
    }
    SupportNodeMainBeam beam;
    std::uint32_t const size_flag = !has_flag(footer->flags, footer_large_flag) ? SMALL_FOOTER_SIZE : LARGE_FOOTER_SIZE;
    beam.select_from(footer);
    SupportFooterColor color;
    color.tinted = false;
    color.color = static_cast<std::int32_t>(footer->resolved_color(style_settings, &color.tinted));
    color.wear_type = style_settings->wear_type;
    SupportBeamFrames frames;
    auto const position = footer->position(&frames);
    auto const tinted_component = has_flag(footer->flags, SupportFlag::dims_tunnel);
    GameObjectRegistrationTarget target = {.track_host = nullptr,
                                           .render_entities = &render_entities,
                                           .children = nullptr,
                                           .parent = nullptr};
    auto value = 1.0f;
    if (tinted_component) {
        value = engine::srgb_to_linear(0.135f);
    }
    auto entity = create_support_footer_entity(job_state, &target, table, &position, &color, &beam, footer->footer_type, footer->connection_style,
                                                footer->rotation, footer->ground_height, value, &size_flag);
    if (entity.get() == nullptr) {
        return;
    }
    auto* const stored = static_cast<engine::GameObject*>(entity.get());
    render_entities.push_back(entity);
    stored->add_to_octree();
    if (tinted_component) {
        apply_support_tint(static_cast<engine::GameObject*>(entity.get()));
    }
}
}
