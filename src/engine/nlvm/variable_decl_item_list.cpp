#include "engine/nlvm/variable_decl_item_list.hpp"

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <vector>

namespace engine::nlvm {
void VariableDeclItemList::prepend(ASTObject* item) {
    items.insert(items.begin(), item);
}

VariableDeclItemList::VariableDeclItemList(SourceLocation const& location) : ASTObjectWithLocation(location) {
}

VariableDeclItemList::~VariableDeclItemList() = default;
}
