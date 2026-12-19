#include "nolimits/support_template_free_node_item.hpp"

namespace nolimits {
void SupportTemplateFreeNodeItem::reset_indices() {
    index = -1;
}

SupportTemplateFreeNodeItem* SupportTemplateFreeNodeItem::as_free_node_item() {
    return this;
}
}
