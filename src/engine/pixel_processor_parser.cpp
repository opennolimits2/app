#include "engine/assign_stmt.hpp"

#include "engine/ast_object_list.hpp"
#include "engine/ast_out_reg.hpp"
#include "engine/ast_stmt_list.hpp"
#include "engine/binary_expr.hpp"
#include "engine/bison_grammar.hpp"
#include "engine/const_expr.hpp"
#include "engine/function_expr.hpp"
#include "engine/in_reg_expr.hpp"
#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/swizzle_expr.hpp"
#include "engine/unary_expr.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine::pixelprocessor {

template <typename Node>
void AstObjectList::link_node(Node* node) {
    objects.push_back(std::unique_ptr<AstObject>(node));
}

AstOutReg* ParserImpl::create_out_reg(std::int32_t line, std::int32_t register_index, std::int32_t mask) {
    auto* const list = objects;
    if (list == nullptr) {
        return nullptr;
    }
    auto* const node = new AstOutReg;
    auto const components = ((mask & 1) + (mask >> 1 & 1) + (mask >> 2 & 1) + (mask >> 3 & 1) - 1) & 0xf;
    node->register_index = register_index;
    node->mask = mask;
    node->line = line;
    node->width = components < 4 && register_index == 0 ? components + 1 : 0;
    list->link_node(node);
    return node;
}

AssignStmt* ParserImpl::create_assign(std::int32_t line, AstOutReg* target, char const* operation, AstExpr* expression) {
    auto* const list = objects;
    if (list == nullptr) {
        return nullptr;
    }
    auto* const node = new AssignStmt;
    node->line = line;
    node->target = target;
    node->expression = expression;
    node->operation = operation;
    list->link_node(node);
    return node;
}

BinaryExpr* ParserImpl::create_binary(std::int32_t line, char operation, AstExpr* left, AstExpr* right) {
    auto* const list = objects;
    if (list == nullptr) {
        return nullptr;
    }
    auto* const node = new BinaryExpr;
    node->line = line;
    node->left = left;
    node->right = right;
    node->left_width = 0;
    node->right_width = 0;
    node->operation = operation;
    list->link_node(node);
    return node;
}

UnaryExpr* ParserImpl::create_unary(std::int32_t line, char operation, AstExpr* operand) {
    auto* const list = objects;
    if (list == nullptr) {
        return nullptr;
    }
    auto* const node = new UnaryExpr;
    node->line = line;
    node->operand = operand;
    node->operation = static_cast<std::uint8_t>(operation);
    list->link_node(node);
    return node;
}

ConstExpr* ParserImpl::create_const(double value, std::int32_t line) {
    auto* const list = objects;
    if (list == nullptr) {
        return nullptr;
    }
    auto* const node = new ConstExpr;
    node->line = line;
    node->value = static_cast<float>(value);
    list->link_node(node);
    return node;
}

InRegExpr* ParserImpl::create_in_reg(std::int32_t line, RegisterBank source, std::int32_t index) {
    auto* const list = objects;
    if (list == nullptr) {
        return nullptr;
    }
    auto* const node = new InRegExpr;
    node->line = line;
    node->source = source;
    node->index = index;
    list->link_node(node);
    return node;
}

FunctionExpr* ParserImpl::create_function(std::int32_t line, char const* name, AstParamList* parameters) {
    auto* const list = objects;
    if (list == nullptr) {
        return nullptr;
    }
    auto* const node = new FunctionExpr;
    node->line = line;
    node->name = name;
    node->parameter_widths = {};
    node->parameters = parameters;
    list->link_node(node);
    return node;
}

SwizzleExpr* ParserImpl::create_swizzle(std::int32_t line, AstExpr* expression, char const* mask) {
    auto* const list = objects;
    if (list == nullptr) {
        return nullptr;
    }
    auto* const node = new SwizzleExpr;
    node->line = line;
    node->mask = mask;
    node->expression = expression;
    node->source_dimension = 0;
    node->swizzle = {};
    node->swizzle_dimension = 0;
    list->link_node(node);
    return node;
}

AstStmtList* ParserImpl::create_statement_list() {
    auto* const list = objects;
    if (list == nullptr) {
        return nullptr;
    }
    auto* const node = new AstStmtList;
    node->line = 0;
    list->link_node(node);
    return node;
}

AstParamList* ParserImpl::create_parameter_list() {
    auto* const list = objects;
    if (list == nullptr) {
        return nullptr;
    }
    auto* const node = new AstParamList;
    list->link_node(node);
    return node;
}

}
