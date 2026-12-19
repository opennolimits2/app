#pragma once

#include "engine/vector.hpp"
#include "nolimits/support_template_item.hpp"
#include "nolimits/support_template_or_prefab.hpp"

#include <cstdint>

namespace nolimits {
struct SupportTemplateRailConnectorItem;

struct SupportTemplateRailConnectorItem : SupportTemplateItem {
    engine::Vector3<float> position;
    float angle_offset;
    std::int32_t index;
    std::int32_t color;
    double size;
    std::uint8_t properties;
    std::uint32_t kind;
    bool dims_tunnel;

    void reset_indices() override;
    SupportTemplateRailConnectorItem* as_rail_connector_item() override;
};
}
