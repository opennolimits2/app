#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>
#include <unordered_set>

namespace engine::nlvm {
struct VariableDeclItem : ASTObjectWithLocation {
    VariableDeclItem(SourceLocation const& location, Symbol* name_value, std::int32_t dimension_count_value, ASTObject* initializer_value);
    ~VariableDeclItem() override;

    IntrusivePointer<Symbol> name;
    ASTObject* initializer = nullptr;
    std::int32_t dimension_count = 0;
};
}
