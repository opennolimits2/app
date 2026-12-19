#include "nolimits/block_order_less.hpp"

#include "engine/string_tools.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track_range.hpp"

#include <algorithm>
#include <vector>

namespace nolimits {
bool BlockOrderLess::operator()(BlockOrderEntry const& left, BlockOrderEntry const& right) const {
    if (left.order < right.order) {
        return true;
    }
    if (left.order != right.order) {
        return false;
    }
    auto* const left_section = left.node->section;
    auto* const right_section = right.node->section;
    if (left_section != nullptr && right_section != nullptr) {
        return engine::compare_case_insensitive_utf8(left_section->settings.name().c_str(), right_section->settings.name().c_str()) < 0;
    }
    return left_section != nullptr && right_section == nullptr;
}
}
