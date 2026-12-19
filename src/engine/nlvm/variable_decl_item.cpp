#include "engine/nlvm/variable_decl_item.hpp"

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>

namespace engine::nlvm {
VariableDeclItem::VariableDeclItem(SourceLocation const& location, Symbol* name_value, std::int32_t dimension_count_value, ASTObject* initializer_value)
    : ASTObjectWithLocation(location), name(IntrusivePointer<Symbol>::retained(name_value)), initializer(initializer_value), dimension_count(dimension_count_value) {}

VariableDeclItem::~VariableDeclItem() = default;
}
