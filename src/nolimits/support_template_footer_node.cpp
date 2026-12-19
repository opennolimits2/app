#include "nolimits/support_template_footer_node.hpp"

namespace nolimits {
void SupportTemplateFooterNode::reset_indices() {
    index = -1;
}

SupportTemplateFooterNode* SupportTemplateFooterNode::as_footer_node_item() {
    return this;
}
}
