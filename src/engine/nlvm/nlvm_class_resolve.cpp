#include "engine/allege.hpp"
#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/code_block_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/field_variable_declaration.hpp"
#include "engine/nlvm/formal_parameter_declaration.hpp"
#include "engine/nlvm/formal_parameter_list.hpp"
#include "engine/nlvm/initializer_block.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::nlvm {

namespace {

constexpr std::int32_t static_method_modifier = 0x8;
constexpr std::int32_t abstract_method_modifier = 0x400;

TypeInfo const& parameter_type(ASTObject* const* parameter) {
    return static_cast<FormalParameterDeclaration const*>(*parameter)->type_info;
}

}

bool MethodDeclaration::implemented_in(ClassDeclaration* const* begin, ClassDeclaration* const* end) const {
    for (auto* position = begin; position != end; ++position) {
        auto const* const owner = *position;
        if (owner->interface_flag) {
            continue;
        }
        for (auto const* const candidate : owner->method_list) {
            auto const& candidate_declaration = *candidate;
            if ((candidate_declaration.modifiers & abstract_method_modifier) != 0) {
                continue;
            }
            if (((candidate_declaration.modifiers ^ modifiers) & 0x7) != 0) {
                continue;
            }
            if (candidate_declaration.name->name != name->name) {
                continue;
            }
            if (!candidate->return_type_info.equals(return_type_info)) {
                continue;
            }
            auto const* const candidate_parameters = candidate->parameters;
            auto const* const abstract_parameters = parameters;
            if (candidate_parameters == abstract_parameters) {
                return true;
            }
            if (candidate_parameters == nullptr) {
                if (abstract_parameters->parameter_count() == 0) {
                    return true;
                }
                continue;
            }
            auto const candidate_count = candidate_parameters->parameter_count();
            if (abstract_parameters == nullptr) {
                if (candidate_count == 0) {
                    return true;
                }
                continue;
            }
            auto const abstract_count = abstract_parameters->parameter_count();
            if (static_cast<std::int32_t>(candidate_count) != static_cast<std::int32_t>(abstract_count)) {
                continue;
            }
            if (static_cast<std::int32_t>(candidate_count) < 1) {
                return true;
            }
            auto matches = true;
            for (std::uint32_t index = 0; index != candidate_count; ++index) {
                if (!parameter_type(candidate_parameters->parameters.data() + index)
                         .equals(parameter_type(abstract_parameters->parameters.data() + index))) {
                    matches = false;
                    break;
                }
            }
            if (matches) {
                return true;
            }
        }
    }
    return false;
}

bool ClassDeclaration::resolve(Compiler* compiler) {
    resolve_passed = 0;
    if (check_passed == 0 || !check_class_hierarchy_ok) {
        return false;
    }
    resolve_passed = 1;
    compiler->field_initializer_index = 0;
    for (auto* const field : field_list) {
        resolve_passed = resolve_declaration(field, compiler) ? (resolve_passed != 0 ? 1 : 0) : 0;
        ++compiler->field_initializer_index;
    }
    compiler->field_initializer_index = -1;
    for (auto* const member : members) {
        auto* const block = const_cast<CodeBlockDeclaration*>(member->query_code_block_declaration());
        if (block == nullptr) {
            continue;
        }
        auto resolves = const_cast<MethodDeclaration*>(block->query_method_declaration()) != nullptr;
        if (!resolves) {
            auto* const initializer = const_cast<InitializerBlock*>(block->query_initializer_block());
            resolves = initializer != nullptr && (initializer->modifiers & static_method_modifier) != 0;
        }
        if (!resolves) {
            continue;
        }
        resolve_passed = resolve_declaration(block, compiler) ? (resolve_passed != 0 ? 1 : 0) : 0;
    }
    if (resolve_passed == 0) {
        return false;
    }
    if ((modifiers & abstract_method_modifier) != 0) {
        return true;
    }
    std::vector<ClassDeclaration*> class_chain;
    std::vector<ClassDeclaration*> leaf_interfaces;
    for (auto* current = this; current != nullptr; current = current->super_class) {
        if (std::find(class_chain.begin(), class_chain.end(), current) == class_chain.end()) {
            class_chain.push_back(current);
        }
        for (auto* interface_declaration : current->interfaces) {
            for (; interface_declaration != nullptr; interface_declaration = interface_declaration->super_class) {
                if (!interface_declaration->interface_flag) {
                    continue;
                }
                ASSERT(interface_declaration->interfaces.empty());
                if (std::find(leaf_interfaces.begin(), leaf_interfaces.end(), interface_declaration) == leaf_interfaces.end()) {
                    leaf_interfaces.push_back(interface_declaration);
                }
            }
        }
    }
    for (std::size_t position = 0; position != class_chain.size(); ++position) {
        auto* const owner = class_chain[position];
        auto const error_code = owner == this ? CompilerMessageCode::abstract_method_in_concrete_class : CompilerMessageCode::abstract_method_not_implemented;
        for (auto* const method : owner->method_list) {
            if ((method->modifiers & abstract_method_modifier) == 0) {
                continue;
            }
            if (method->implemented_in(class_chain.data(), class_chain.data() + position)) {
                continue;
            }
            owner->report_unimplemented_method(compiler, error_code, method);
            resolve_passed = 0;
        }
    }
    for (auto* const interface_declaration : leaf_interfaces) {
        for (auto* const method : interface_declaration->method_list) {
            ASSERT((method->modifiers & abstract_method_modifier) != 0);
            if (method->implemented_in(class_chain.data(), class_chain.data() + class_chain.size())) {
                continue;
            }
            interface_declaration->report_unimplemented_method(compiler, CompilerMessageCode::abstract_method_not_implemented, method);
            resolve_passed = 0;
        }
    }
    return resolve_passed != 0;
}

}
