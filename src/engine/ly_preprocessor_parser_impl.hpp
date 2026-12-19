#pragma once

#include "engine/file_path.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/ly_preprocessor_parser_interface.hpp"
#include "engine/ly_preprocessor_scanner.hpp"
#include "engine/lypreprocessor/expression.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct LYPreprocessorGrammarTables;

struct LYPreprocessorParserImpl : SimpleStringParser, LYPreprocessorParserInterface {
    LYPreprocessorParserImpl();
    ~LYPreprocessorParserImpl() override;
    void report_error(std::int32_t line, char const* message) override;
    LYPreprocessorScanner* scanner() const override;
    void set_result(lypreprocessor::Expression const* expression) override;
    lypreprocessor::Expression* create_const_int(std::int32_t value) override;
    lypreprocessor::Expression* create_boolean_and(lypreprocessor::Expression const* left, lypreprocessor::Expression const* right) override;
    lypreprocessor::Expression* create_boolean_or(lypreprocessor::Expression const* left, lypreprocessor::Expression const* right) override;
    lypreprocessor::Expression* create_binary_alu(lypreprocessor::Expression const* left, char const* operation,
                                                  lypreprocessor::Expression const* right) override;
    lypreprocessor::Expression* create_unary(char operation, lypreprocessor::Expression const* operand) override;

    lypreprocessor::Expression const* parse(char const* text, FilePath const& path);

    std::unique_ptr<LYPreprocessorScanner> scanner_object;
    lypreprocessor::Expression const* result = nullptr;
    std::vector<std::unique_ptr<lypreprocessor::Expression>> expressions;
    std::int32_t parse_ly_preprocessor_grammar();

    static LYPreprocessorGrammarTables const& grammar_tables();

private:
    template <typename Expression, typename... Arguments>
    Expression* allocate_expression(Arguments... arguments);
};
}
