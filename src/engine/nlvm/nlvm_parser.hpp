#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/formal_parameter_list.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/nlvm_import_statement.hpp"
#include "engine/nlvm/nlvm_method_info.hpp"
#include "engine/nlvm/nlvm_operations.hpp"
#include "engine/nlvm/parser_location.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct File;

}

namespace engine::nlvm {

enum class CompilerMessageCode : std::int32_t;
struct Compiler;
struct Scanner;
struct Symbol;
struct ImportStmt;
struct ClassDeclaration;
struct MethodDeclaration;
struct ExpressionView;
struct ExpressionListView;
struct Statement;
struct StatementList;
struct SymbolList;
struct VariableDeclItem;
struct VariableDeclItemList;
struct FormalParameterDeclaration;
struct FormalParameterList;
struct ASTObject;
struct ArrayInitializerExpressionView;
struct NewArrayExpressionView;
struct SourceLocation;

struct ParserValue {
    Symbol* symbol = nullptr;
    ASTObject* node = nullptr;
    FormalParameterList* parameters = nullptr;
    std::int32_t modifiers = 0;
    std::int32_t dimensions = 0;
    bool is_interface = false;
    UnaryOperation unary_operation = UnaryOperation::plus;
    AssignmentOperation assignment_operation = AssignmentOperation::assign;
};

struct ParserSource {
    FilePath path;
    std::string package_name;
    std::string token_text;
    ClassSourcePath base_path;
    MethodExtras extras;
    IntrusivePointer<Symbol> resource;
    std::vector<char> text;

    ParserSource() = default;
    ParserSource(ParserSource const&) = delete;
    ParserSource& operator=(ParserSource const&) = delete;
};

inline nlvm::ParserLocation reduced_location(std::vector<nlvm::ParserLocation> const& locations, std::size_t top, std::size_t length) {
    auto const& last = locations[top];
    if (length == 0) {
        return {.first_line = last.last_line, .first_column = last.last_column, .last_line = last.last_line, .last_column = last.last_column};
    }
    auto const& first = locations[top + 1 - length];
    return {.first_line = first.first_line, .first_column = first.first_column, .last_line = last.last_line, .last_column = last.last_column};
}
}
