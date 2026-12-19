#include "engine/gui/gui_tree_item.hpp"

#include "engine/gui/tree_item.hpp"
#include "engine/ref_object.hpp"

#include <vector>

namespace engine::gui {

IntrusivePointer<TreeItem> create_tree_item() {
    return IntrusivePointer<TreeItem>{new TreeItem()};
}

bool TreeViewUtils::DeselectTreeIterator::visit(TreeItem* item) {
    if (!item->selected) {
        return true;
    }
    item->selected = false;
    auto* const output = deselected;
    if (output == nullptr) {
        return true;
    }
    output->push_back(IntrusivePointer<TreeItem>::retained(item));
    return true;
}

bool TreeViewUtils::FindItemForUserObjectTreeIterator::visit(TreeItem* item) {
    auto payload = item->retained_user_object();
    auto* candidate = payload.get();
    if (predicate(candidate)) {
        if (found.get() != item) {
            found = IntrusivePointer<TreeItem>::retained(item);
        }
    }
    return found == nullptr;
}

TreeViewUtils::FindItemForUserObjectTreeIterator::~FindItemForUserObjectTreeIterator() = default;
}
