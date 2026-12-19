#include "nolimits/support_template_rail_connector_item.hpp"

namespace nolimits {
void SupportTemplateRailConnectorItem::reset_indices() {
    index = -1;
}

SupportTemplateRailConnectorItem* SupportTemplateRailConnectorItem::as_rail_connector_item() {
    return this;
}
}
