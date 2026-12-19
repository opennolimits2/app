#include "nolimits/support_template_beam_node_item.hpp"

namespace nolimits {
void SupportTemplateBeamNodeItem::reset_indices() {
    beam_index = -1;
    node_index = -1;
}

SupportTemplateBeamNodeItem* SupportTemplateBeamNodeItem::as_beam_node_item() {
    return this;
}
}
