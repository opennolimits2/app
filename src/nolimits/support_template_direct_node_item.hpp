#pragma once

#include "engine/vector.hpp"
#include "nolimits/support_template_node_item.hpp"
#include "nolimits/support_template_or_prefab.hpp"

namespace nolimits {
struct SupportTemplateNodeItem;
struct SupportTemplateDirectNodeItem;

struct SupportTemplateDirectNodeItem : SupportTemplateNodeItem {
    engine::Vector3<float> position;

    SupportTemplateDirectNodeItem* as_direct_node_item() override;
};
}
