#include "engine/parser_interface.hpp"

#include "engine/assign_stmt.hpp"
#include "engine/ast_out_reg.hpp"
#include "engine/ast_stmt_list.hpp"
#include "engine/binary_expr.hpp"
#include "engine/bison_grammar.hpp"
#include "engine/const_expr.hpp"
#include "engine/function_expr.hpp"
#include "engine/in_reg_expr.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/pixel_processor_scanner.hpp"
#include "engine/swizzle_expr.hpp"
#include "engine/unary_expr.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::pixelprocessor {
namespace {
constexpr BisonGrammar PIXEL_PROCESSOR_GRAMMAR = {
    .final_state = 8,
    .last_table_index = 54,
    .default_action = -31,
    .token_symbol_count = 22,
    .maximum_token = 264,
};
}

BisonResult ParserInterface::parse_grammar() {
    auto const result = PIXEL_PROCESSOR_GRAMMAR.run_bison_grammar<ParserValue, std::int8_t>(
        grammar_tables(),
        [&](ParserValue& value, nlvm::ParserLocation& location) {
            auto& token_scanner = *scanner();
            auto const token = token_scanner.scan();
            value = token_scanner.value;
            location = token_scanner.location;
            return token;
        },
        [&](std::int32_t rule, ParserValue& value, ParserValue* values, nlvm::ParserLocation const* locations) {
            switch (rule) {
            case 2:
                set_statements(values[0].statement);
                break;
            case 3:
                value.statement = create_statement_list();
                break;
            case 5:
                value.statement = add_statement(static_cast<AstStmtList*>(values[-1].statement), values[0].statement);
                break;
            case 6:
                value.statement = add_statement(create_statement_list(), values[0].statement);
                break;
            case 7:
            case 8:
            case 9: {
                static constexpr std::array<char const*, 3> OPERATIONS = {"=", "+=", "-="};
                auto const operator_line = locations[-2].first_line;
                auto* const target = create_out_reg(locations[-4].first_line, values[-4].integer, values[-3].integer);
                value.statement = create_assign(operator_line, target, OPERATIONS[static_cast<std::size_t>(rule - 7)], values[-1].expression);
                break;
            }
            case 10:
                value.integer = full_mask();
                break;
            case 11:
                value.integer = parse_mask(locations[-1].first_line, values[0].text);
                break;
            case 14:
                value.expression = create_binary(locations[-2].first_line, '+', values[-2].expression, values[0].expression);
                break;
            case 15:
                value.expression = create_binary(locations[-2].first_line, '-', values[-2].expression, values[0].expression);
                break;
            case 17:
                value.expression = create_binary(locations[-2].first_line, '*', values[-2].expression, values[0].expression);
                break;
            case 18:
                value.expression = create_binary(locations[-2].first_line, '/', values[-2].expression, values[0].expression);
                break;
            case 20:
                value.expression = create_unary(locations[-1].first_line, '-', values[0].expression);
                break;
            case 21:
            case 35:
            case 38:
            case 41:
                value = values[0];
                break;
            case 23:
                value.expression = create_swizzle(locations[-1].first_line, values[-2].expression, values[0].text);
                break;
            case 25:
                value.expression = create_in_reg(locations[0].first_line, RegisterBank::input, values[0].integer);
                break;
            case 26:
                value.expression = create_in_reg(locations[0].first_line, RegisterBank::output, values[0].integer);
                break;
            case 27:
                value = values[-1];
                break;
            case 29:
                value.expression = create_const(values[0].number, locations[0].first_line);
                break;
            case 30:
                value.expression = create_function(locations[-3].first_line, values[-3].text, values[-1].parameters);
                break;
            case 31:
            case 33:
                value.integer = 0;
                break;
            case 32:
            case 34:
                value.integer = values[-1].integer;
                break;
            case 36:
                value.number = static_cast<double>(values[0].integer);
                break;
            case 37:
                value.parameters = create_parameter_list();
                break;
            case 39:
                value.parameters = add_parameter(create_parameter_list(), values[0].expression);
                break;
            case 40:
                value.parameters = add_parameter(values[-2].parameters, values[0].expression);
                break;
            default:
                break;
            }
        },
        [&](nlvm::ParserLocation const& location, char const* message) { report_error(location.first_line, message); });
    return result;
}
}
