#pragma once

#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"

#include <cstddef>

namespace engine::nlvm {
struct ClassDeclarationMap {
    SymbolKeyMap<ClassDeclaration> map;

    ClassDeclarationMap();
    ClassDeclarationMap(ClassDeclarationMap const&) = delete;
    ClassDeclarationMap& operator=(ClassDeclarationMap const&) = delete;
    void reserve(std::size_t count);
    ClassDeclaration** find(Symbol* name);
    void insert(Symbol* name, ClassDeclaration* const* declaration);
    std::size_t size() const;
    ClassDeclaration* at(std::size_t index) const;
    ClassDeclaration* find_unchecked() const;
    ClassDeclaration* find_unchecked_hierarchy() const;
    void erase_declaration(ClassDeclaration* declaration);
};
}
