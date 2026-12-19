#include "nolimits/multi_browser_entry.hpp"

#include "engine/xml_tag_iterator.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_entry_less.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
MultiBrowserEntry* MultiBrowserEntry::find_child_group(std::string const& group_name) const {
    for (auto const& child : children) {
        if (child->is_group() && child->name == group_name) {
            return child.get();
        }
    }
    return nullptr;
}

void MultiBrowserEntry::describe(MultiBrowserEntryDescription& description) const {
    description.hidden = false;
    description.update_pending = false;
    auto const permanent = is_permanent();
    description.write_protected = permanent;
    description.user_entry = !permanent;
    description.name = name;
    if (is_group()) {
        description.path.assign_string(name);
        description.is_folder = true;
        description.tags.clear();
        return;
    }
    description.path.assign(path);
    description.is_folder = false;
    description.tags = tags;
}

void MultiBrowserEntry::adopt_child(engine::IntrusivePointer<MultiBrowserEntry> const& child) {
    child->parent = this;
    children.push_back(child);
}

bool MultiBrowserEntry::is_group() const {
    return has_flag(flags, MultiBrowserEntryFlag::group);
}

bool MultiBrowserEntry::is_permanent() const {
    return has_flag(flags, MultiBrowserEntryFlag::permanent);
}

bool MultiBrowserEntry::contains_removable_entry() const {
    auto const count = static_cast<std::int32_t>(children.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* child = child_at(static_cast<std::uint32_t>(index));
        if (child->is_group() ? child->contains_removable_entry() : !child->is_permanent()) {
            return true;
        }
    }
    return false;
}

bool MultiBrowserEntry::contains_matching_entry(void const* file_filter) const {
    auto const count = static_cast<std::int32_t>(children.size());
    if (is_group() && !is_permanent() && count == 0) {
        return true;
    }
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* child = child_at(static_cast<std::uint32_t>(index));
        if (!child->is_group()) {
            if (static_cast<engine::gui::FileFilter const*>(file_filter)->matches(child->path)) {
                return true;
            }
            continue;
        }
        if (child->is_group() && !child->is_permanent() && static_cast<std::uint32_t>(child->children.size()) == 0) {
            return true;
        }
        if (child->contains_matching_entry(file_filter)) {
            return true;
        }
    }
    return false;
}

MultiBrowserEntry::MultiBrowserEntry(engine::FilePath const& path, MultiBrowserEntryFlag flags) : path(path), flags(flags) {}

MultiBrowserEntry::~MultiBrowserEntry() = default;

void MultiBrowserEntry::remove_child(MultiBrowserEntry* child) {
    auto const count = static_cast<std::int32_t>(children.size());
    if (count < 1) {
        return;
    }
    std::size_t index = 0;
    while (child_at(index) != child) {
        ++index;
        if (index == static_cast<std::uint32_t>(count)) {
            return;
        }
    }
    auto const removed = std::move(children[index]);
    removed->parent = nullptr;
    children.erase(children.begin() + static_cast<std::ptrdiff_t>(index));
}

void MultiBrowserEntry::sort_entries() {
    if (children.empty()) {
        return;
    }
    for (auto const& child : children) {
        child->sort_entries();
    }
    std::sort(children.begin(), children.end(), MultiBrowserEntryLess{});
}
}
