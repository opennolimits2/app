#include "nolimits/multi_browser_entry_less.hpp"

#include "engine/string_tools.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_entry.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
bool MultiBrowserEntryLess::operator()(engine::IntrusivePointer<MultiBrowserEntry> const& left_entry,
                                       engine::IntrusivePointer<MultiBrowserEntry> const& right_entry) const {
    auto const* const left = left_entry.get();
    auto const* const right = right_entry.get();
    if (left->is_group() && !right->is_group()) {
        return true;
    }
    if (has_flag(left->flags ^ right->flags, MultiBrowserEntryFlag::group)) {
        return false;
    }
    if (left->is_group()) {
        return engine::compare_case_insensitive_utf8(left->name.c_str(), right->name.c_str()) == -1;
    }
    return file_path_less(left->path, right->path);
}
}
