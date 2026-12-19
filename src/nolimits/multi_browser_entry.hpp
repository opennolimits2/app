#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/directory_listing.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/multi_browser_entry_flag.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace nolimits {
struct MultiBrowserEntryDescription;

struct MultiBrowserEntry : engine::RefObject {
    MultiBrowserEntry(engine::FilePath const& path, MultiBrowserEntryFlag flags);
    ~MultiBrowserEntry() override;

    MultiBrowserEntry* parent = nullptr;
    std::vector<engine::IntrusivePointer<MultiBrowserEntry>> children;
    engine::FilePath path;
    std::string name;
    std::string tags;
    MultiBrowserEntryFlag flags = {};

    void remove_child(MultiBrowserEntry* child);
    void describe(MultiBrowserEntryDescription& description) const;

    bool is_group() const;
    bool is_permanent() const;
    bool contains_removable_entry() const;
    bool contains_matching_entry(void const* file_filter) const;
    void sort_entries();
    MultiBrowserEntry* find_child_group(std::string const& group_name) const;
    MultiBrowserEntry* child_at(std::size_t index) const {
        ASSERT_VECTOR_INDEX(index, children.size());
        return children[index].get();
    }
    void adopt_child(engine::IntrusivePointer<MultiBrowserEntry> const& child);
};
}
