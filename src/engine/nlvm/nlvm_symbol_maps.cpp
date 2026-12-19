#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/class_declaration_map.hpp"
#include "engine/nlvm/declaration_scope.hpp"
#include "engine/nlvm/field_map.hpp"
#include "engine/nlvm/local_declaration_map.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/method_map.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/variable_declaration.hpp"

#include <unordered_map>

namespace engine::nlvm {
namespace {
template <typename Value>
Value** find_by_symbol(SymbolKeyMap<Value> const& map, Symbol* name) {
    auto const held_name = IntrusivePointer<Symbol>::retained(name);
    SymbolKey const key{.text = name->name.c_str(), .hash = name->hash};
    auto const found = map.find(key);
    Value** result = nullptr;
    if (found != map.end()) {
        result = const_cast<Value**>(&found->second);
    }
    return result;
}

template <typename Value>
void insert_by_symbol(SymbolKeyMap<Value>& map, Symbol* name, Value* value) {
    map.insert({SymbolKey{.text = name->name.c_str(), .hash = name->hash, .symbol = IntrusivePointer<Symbol>::retained(name)}, value});
}
}

ClassDeclaration** ClassDeclarationMap::find(Symbol* name) {
    return find_by_symbol(map, name);
}

void ClassDeclarationMap::insert(Symbol* name, ClassDeclaration* const* declaration) {
    insert_by_symbol(map, name, *declaration);
}

VariableDeclaration** FieldMap::find(Symbol* name) const {
    return find_by_symbol(map, name);
}

void LocalDeclarationMap::insert(Symbol* name, Declaration* const* declaration) {
    insert_by_symbol(map, name, *declaration);
}

void FieldMap::insert(Symbol* name, VariableDeclaration* declaration) {
    insert_by_symbol(map, name, declaration);
}

MethodDeclaration** MethodMap::find(Symbol* name) const {
    return find_by_symbol(map, name);
}

void MethodMap::insert(Symbol* name, MethodDeclaration* method) {
    insert_by_symbol(map, name, method);
}

Declaration** LocalDeclarationMap::find(Symbol* name) const {
    return find_by_symbol(map, name);
}

Declaration** DeclarationScope::find(Symbol* name) const {
    return find_by_symbol(map, name);
}

void DeclarationScope::insert(Symbol* name, Declaration* const* declaration) {
    insert_by_symbol(map, name, *declaration);
}
}
