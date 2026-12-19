#pragma once

#include "engine/gui/tree_item.hpp"
#include "engine/gui/tree_item_iterator.hpp"
#include "engine/intrusive_pointer.hpp"

#include <functional>
#include <vector>

namespace engine::gui {
struct TreeItem;

struct TreeItemIteratorWithFunction : TreeItemIterator {
    bool visit(TreeItem* item) override;

    std::function<bool(TreeItem*)> function;
};
}
