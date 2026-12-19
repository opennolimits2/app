#pragma once

#include "nolimits/support_flags.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/support_template_direct_node_item.hpp"
#include "nolimits/support_template_or_prefab.hpp"

#include <cstdint>

namespace nolimits {
struct SupportTemplateDirectNodeItem;
struct SupportTemplateFooterNode;

struct SupportTemplateFooterNode : SupportTemplateDirectNodeItem {
    float base_angle;
    float height_offset;
    std::int32_t color;
    FooterType base_style;
    FooterConnectionStyle connection_style;
    SupportFlag slot_bits;
    std::int32_t index;

    void reset_indices() override;
    SupportTemplateFooterNode* as_footer_node_item() override;
};
}
