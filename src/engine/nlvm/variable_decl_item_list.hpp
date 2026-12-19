#pragma once

#include "engine/file_path.hpp"
#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <unordered_set>
#include <vector>

namespace engine::nlvm {
struct VariableDeclItemList : ASTObjectWithLocation {
    explicit VariableDeclItemList(SourceLocation const& location);
    ~VariableDeclItemList() override;

    std::vector<ASTObject*> items;

    void prepend(ASTObject* item);
};
}
