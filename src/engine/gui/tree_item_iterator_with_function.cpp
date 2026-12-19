#include "engine/gui/tree_item_iterator_with_function.hpp"

#include "engine/gui/tree_item.hpp"

namespace engine::gui {
bool TreeItemIteratorWithFunction::visit(TreeItem* item) {
    return function(item);
}
}
