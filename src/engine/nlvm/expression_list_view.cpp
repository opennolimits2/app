#include "engine/nlvm/expression_list_view.hpp"

#include "engine/nlvm/expression_view.hpp"

#include <vector>

namespace engine::nlvm {
ExpressionListView::~ExpressionListView() = default;

void ExpressionListView::prepend(ExpressionView* argument) {
    elements.insert(elements.begin(), argument);
}
}
