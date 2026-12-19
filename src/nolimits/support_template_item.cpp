#include "nolimits/support_template_item.hpp"

#include "nolimits/support_template_beam_item.hpp"
#include "nolimits/support_template_beam_node_item.hpp"
#include "nolimits/support_template_direct_node_item.hpp"
#include "nolimits/support_template_footer_node.hpp"
#include "nolimits/support_template_free_node_item.hpp"
#include "nolimits/support_template_node_item.hpp"
#include "nolimits/support_template_rail_connector_item.hpp"

namespace nolimits {
SupportTemplateBeamItem* SupportTemplateItem::as_beam_item() {
    return nullptr;
}

SupportTemplateNodeItem* SupportTemplateItem::as_node_item() {
    return nullptr;
}

SupportTemplateRailConnectorItem* SupportTemplateItem::as_rail_connector_item() {
    return nullptr;
}

SupportTemplateDirectNodeItem* SupportTemplateItem::as_direct_node_item() {
    return nullptr;
}

SupportTemplateFreeNodeItem* SupportTemplateItem::as_free_node_item() {
    return nullptr;
}

SupportTemplateBeamNodeItem* SupportTemplateItem::as_beam_node_item() {
    return nullptr;
}

SupportTemplateFooterNode* SupportTemplateItem::as_footer_node_item() {
    return nullptr;
}
}
