#pragma once

namespace nolimits {
struct SupportTemplateBeamItem;
struct SupportTemplateNodeItem;
struct SupportTemplateDirectNodeItem;
struct SupportTemplateFreeNodeItem;
struct SupportTemplateBeamNodeItem;
struct SupportTemplateFooterNode;
struct SupportTemplateRailConnectorItem;

struct SupportTemplateItem {
    virtual ~SupportTemplateItem() = default;
    virtual void reset_indices() = 0;
    virtual SupportTemplateBeamItem* as_beam_item();
    virtual SupportTemplateNodeItem* as_node_item();
    virtual SupportTemplateRailConnectorItem* as_rail_connector_item();
    virtual SupportTemplateDirectNodeItem* as_direct_node_item();
    virtual SupportTemplateFreeNodeItem* as_free_node_item();
    virtual SupportTemplateBeamNodeItem* as_beam_node_item();
    virtual SupportTemplateFooterNode* as_footer_node_item();
};
}
