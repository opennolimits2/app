#include "nolimits/support_clear_attached_beams_cache_node_iterator.hpp"

#include "nolimits/supports.hpp"

namespace nolimits {
void SupportClearAttachedBeamsCacheNodeIterator::visit(SupportNode* node) const {
    node->cache_first_attached_beam = nullptr;
}
}
