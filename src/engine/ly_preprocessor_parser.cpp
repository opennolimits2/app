#include "engine/ly_preprocessor_parser.hpp"

#include "engine/ly_preprocessor_parser_impl.hpp"
#include "engine/lypreprocessor/binary_alu_expression.hpp"
#include "engine/lypreprocessor/boolean_and_expression.hpp"
#include "engine/lypreprocessor/boolean_or_expression.hpp"
#include "engine/lypreprocessor/const_int_expression.hpp"
#include "engine/lypreprocessor/unary_expression.hpp"
#include "engine/preprocessor/preprocessor.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace engine {

template <typename Expression, typename... Arguments>
Expression* LYPreprocessorParserImpl::allocate_expression(Arguments... arguments) {
    auto* const expression = new Expression(arguments...);
    expressions.push_back(std::unique_ptr<lypreprocessor::Expression>(expression));
    return expression;
}

lypreprocessor::Expression* LYPreprocessorParserImpl::create_const_int(std::int32_t value) {
    return allocate_expression<lypreprocessor::ConstIntExpression>(value);
}

lypreprocessor::Expression* LYPreprocessorParserImpl::create_boolean_and(lypreprocessor::Expression const* left, lypreprocessor::Expression const* right) {
    return allocate_expression<lypreprocessor::BooleanAndExpression>(left, right);
}

lypreprocessor::Expression* LYPreprocessorParserImpl::create_boolean_or(lypreprocessor::Expression const* left, lypreprocessor::Expression const* right) {
    return allocate_expression<lypreprocessor::BooleanOrExpression>(left, right);
}

lypreprocessor::Expression* LYPreprocessorParserImpl::create_binary_alu(lypreprocessor::Expression const* left, char const* operation,
                                                                        lypreprocessor::Expression const* right) {
    return allocate_expression<lypreprocessor::BinaryAluExpression>(left, operation, right);
}

lypreprocessor::Expression* LYPreprocessorParserImpl::create_unary(char operation, lypreprocessor::Expression const* operand) {
    return allocate_expression<lypreprocessor::UnaryExpression>(operation, operand);
}

namespace preprocessor {
std::int32_t evaluate_expression(char const* text, FilePath const& path, std::string& error) {
    LYPreprocessorParserImpl parser;
    auto const* expression = parser.parse(text, path);
    if (parser.has_error) {
        error = parser.error_message;
        return 0;
    }
    if (expression == nullptr) {
        error.assign("Cannot parse expression");
        return 0;
    }
    return expression->evaluate(error);
}
}
}
