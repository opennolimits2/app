#pragma once

#include "engine/gui/gui_text_pair.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/tree_item.hpp"
#include "engine/gui/tree_item_iterator.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace engine::gui {
struct TreeItem;

struct TreeViewUtils {
    struct DeselectTreeIterator;
    struct FindItemForUserObjectTreeIterator;
};

struct TreeViewUtils::DeselectTreeIterator : TreeItemIterator {
    explicit DeselectTreeIterator(std::vector<IntrusivePointer<TreeItem>>* deselected) : deselected(deselected) {}
    bool visit(TreeItem* item) override;

    std::vector<IntrusivePointer<TreeItem>>* deselected = nullptr;
};

struct TreeViewUtils::FindItemForUserObjectTreeIterator : TreeItemIterator {
    ~FindItemForUserObjectTreeIterator() override;
    bool visit(TreeItem* item) override;

    std::function<bool(RefObject*)> predicate;
    IntrusivePointer<TreeItem> found;
};

IntrusivePointer<TreeItem> create_tree_item();
}
