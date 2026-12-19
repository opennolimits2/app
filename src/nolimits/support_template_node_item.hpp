#pragma once

#include "nolimits/support_template_item.hpp"

namespace nolimits {
struct SupportTemplateNodeItem;

struct SupportTemplateNodeItem : SupportTemplateItem {
    SupportTemplateNodeItem* as_node_item() override;
};
}
