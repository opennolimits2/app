#include "nolimits/support_template_beam_item.hpp"

namespace nolimits {
void SupportTemplateBeamItem::reset_indices() {
    beam_index = -1;
    node_counter = 0;
}

SupportTemplateBeamItem* SupportTemplateBeamItem::as_beam_item() {
    return this;
}
}
