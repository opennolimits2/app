#pragma once

#include "nolimits/support_flags.hpp"
#include "nolimits/support_template_direct_node_item.hpp"
#include "nolimits/support_template_or_prefab.hpp"

#include <cstdint>

namespace nolimits {
struct SupportTemplateDirectNodeItem;
struct SupportTemplateFreeNodeItem;

struct SupportTemplateFreeNodeItem : SupportTemplateDirectNodeItem {
    std::int32_t index;
    SupportFlag slot_bits;

    void reset_indices() override;
    SupportTemplateFreeNodeItem* as_free_node_item() override;
};
}
