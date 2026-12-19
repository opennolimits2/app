#pragma once

#include "engine/vector.hpp"
#include "nolimits/beam_profile.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_template_item.hpp"
#include "nolimits/support_template_or_prefab.hpp"

#include <cstdint>

namespace nolimits {
struct SupportTemplateBeamItem;

struct SupportTemplateBeamItem : SupportTemplateItem {
    std::int32_t start_item_index;
    std::int32_t end_item_index;
    std::int32_t start_rail_index;
    std::int32_t end_rail_index;
    std::int32_t beam_index;
    std::int32_t node_counter;
    BeamType type;
    engine::Vector2<float> size;
    float roll;
    SupportFlag flags;
    std::int32_t color;
    engine::Vector2<float> offset;
    float start_height_offset;
    float end_height_offset;
    float start_extension;
    float end_extension;

    void reset_indices() override;
    SupportTemplateBeamItem* as_beam_item() override;
};
}
