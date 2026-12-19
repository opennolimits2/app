#include "engine/lypreprocessor/binary_alu_expression.hpp"

#include "engine/lypreprocessor/binary_expression.hpp"
#include "engine/lypreprocessor/expression.hpp"

#include <cstdint>
#include <cstring>
#include <string>

namespace engine::lypreprocessor {
BinaryAluExpression::BinaryAluExpression(Expression const* left, char const* operation, Expression const* right)
    : BinaryExpression(left, right), operation(operation) {}

std::int32_t BinaryAluExpression::evaluate(std::string& error) const {
    auto left = this->left->evaluate(error);
    auto right = this->right->evaluate(error);
    if (std::strcmp(operation, "==") == 0) {
        return left == right;
    }
    if (std::strcmp(operation, "!=") == 0) {
        return left != right;
    }
    if (std::strcmp(operation, "<=") == 0) {
        return left <= right;
    }
    if (std::strcmp(operation, "<") == 0) {
        return left < right;
    }
    if (std::strcmp(operation, ">=") == 0) {
        return left >= right;
    }
    if (std::strcmp(operation, ">") == 0) {
        return left > right;
    }
    if (std::strcmp(operation, "+") == 0) {
        return static_cast<std::int32_t>(static_cast<std::uint32_t>(right) + static_cast<std::uint32_t>(left));
    }
    if (std::strcmp(operation, "-") == 0) {
        return static_cast<std::int32_t>(static_cast<std::uint32_t>(left) - static_cast<std::uint32_t>(right));
    }
    if (std::strcmp(operation, "*") == 0) {
        return static_cast<std::int32_t>(static_cast<std::uint32_t>(right) * static_cast<std::uint32_t>(left));
    }
    if (std::strcmp(operation, "/") == 0) {
        if (right != 0) {
            return left / right;
        }
    } else if (std::strcmp(operation, "%") == 0) {
        if (right != 0) {
            return left % right;
        }
    } else {
        if (error.empty()) {
            error = "unknown binary alu op: ";
            error += operation;
        }
        return 0;
    }
    if (error.empty()) {
        error = "division by zero";
    }
    return 0;
}
}
