#pragma once

#include "nolimits/beam_node_type.hpp"
#include "nolimits/support_template_node_item.hpp"
#include "nolimits/support_template_or_prefab.hpp"

#include <cstdint>

namespace nolimits {
struct SupportTemplateNodeItem;
struct SupportTemplateBeamNodeItem;

struct SupportTemplateBeamNodeItem : SupportTemplateNodeItem {
    std::int32_t beam_item_index;
    float relative_position;
    BeamNodeType node_type;
    std::int32_t beam_index;
    std::int32_t node_index;

    void reset_indices() override;
    SupportTemplateBeamNodeItem* as_beam_node_item() override;
};
}
