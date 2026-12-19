#include "nolimits/support_beams_build.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/matrix.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/supports.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
std::int32_t bolt_or_nut_option(BeamNodeType node_type) {
    switch (node_type) {
    case BeamNodeType::small_nuts:
        return 8;
    case BeamNodeType::ledger_nuts_normal:
        return 9;
    case BeamNodeType::ledger_nuts_special:
        return 10;
    case BeamNodeType::ledger_bolts_special:
        return 11;
    default:
        return 7;
    }
}
}

void build_support_generated_node(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table, SupportBeam* beam,
                                  SupportBeamNode* node, bool tinted, std::uint32_t const* layers, NLCoaster* coaster) {
    auto const option = bolt_or_nut_option(node->node_type);
    engine::Matrix4x3rm<float> frame;
    if (!beam_attachment_frame(beam, frame, node->relative_position)) {
        return;
    }
    auto const cache_index = beam->cache_index;
    if (coaster != nullptr && cache_index != -1) {
        auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(cache_index));
        ASSERT_VECTOR_INDEX(index, coaster->tracks.size());
        GameObjectRegistrationTarget target = {.track_host = coaster->tracks.data() +index};
        std::uint32_t const render_layers = *layers;
        auto sky_light_factor = 1.0f;
        if (tinted) {
            sky_light_factor = engine::srgb_to_linear(0.135f);
        }
        target.spawn_bolt_or_nut(job_state, table, &frame, option,
                          &render_layers, sky_light_factor);
        return;
    }
    GameObjectRegistrationTarget target = {.render_entities = &render_entities};
    std::uint32_t const render_layers = *layers;
    auto sky_light_factor = 1.0f;
    if (tinted) {
        sky_light_factor = engine::srgb_to_linear(0.135f);
    }
    target.spawn_bolt_or_nut(job_state, table, &frame, option,
                      &render_layers, sky_light_factor);
}
}
