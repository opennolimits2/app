#pragma once

#include "engine/file_path.hpp"
#include "engine/nlvm/ast_object.hpp"

#include <cstdint>
#include <unordered_set>
#include <vector>

namespace engine::nlvm {
struct FormalParameterList : ASTObject {
    ~FormalParameterList() override;

    std::vector<ASTObject*> parameters;

    void prepend(ASTObject* parameter);
    std::uint32_t parameter_count() const;
};
}
