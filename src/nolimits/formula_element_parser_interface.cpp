#include "nolimits/formula_element_parser_interface.hpp"

#include "engine/string_tools.hpp"
#include "nolimits/formula_element_parser.hpp"
#include "nolimits/formula_element_scanner.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr engine::BisonGrammar FORMULA_GRAMMAR = {
    .final_state = 11,
    .last_table_index = 60,
    .default_action = -50,
    .token_symbol_count = 21,
    .maximum_token = 263,
};
}

engine::BisonResult FormulaElementParserInterface::parse_grammar() {
    using Node = FormulaElementASTObject;
    auto const result = FORMULA_GRAMMAR.run_bison_grammar<FormulaSemanticValue, std::int8_t>(
        formula_grammar_tables(),
        [&](FormulaSemanticValue& value, engine::nlvm::ParserLocation& location) {
            auto& token_scanner = *scanner();
            auto const token = token_scanner.scan();
            value = token_scanner.value;
            location = token_scanner.location;
            return token;
        },
        [&](std::int32_t rule, FormulaSemanticValue& value, FormulaSemanticValue* values, engine::nlvm::ParserLocation const* locations) {
            auto const statements_at = [&](std::ptrdiff_t offset) { return static_cast<FormulaElementStmtList*>(values[offset].node); };
            auto const cases_at = [&](std::ptrdiff_t offset) { return static_cast<FormulaElementCaseList*>(values[offset].node); };
            auto const case_at = [&](std::ptrdiff_t offset) { return static_cast<FormulaElementCase*>(values[offset].node); };
            auto const parameters_at = [&](std::ptrdiff_t offset) { return static_cast<FormulaElementParamList*>(values[offset].node); };
            auto const assign_case = [&](std::ptrdiff_t line_offset, std::ptrdiff_t low_flag, std::ptrdiff_t low, Node* high, std::ptrdiff_t high_flag,
                                         std::ptrdiff_t body) {
                value.node = create_case(locations[line_offset].first_line, values[low_flag].is_closing_bracket, values[low].node, high,
                                                         static_cast<std::uint32_t>(!values[high_flag].is_closing_bracket), values[body].node);
            };
            switch (rule) {
            case 2:
                set_statements(values[0].node);
                break;
            case 3:
                value.node = create_statement_list();
                break;
            case 4:
            case 7:
            case 8:
            case 13:
            case 21:
            case 22:
            case 25:
            case 28:
            case 30:
            case 31:
            case 34:
            case 38:
            case 41:
                value = values[0];
                break;
            case 5: {
                auto* const statement = values[0].node;
                auto* const list = create_statement_list();
                value.node = add_statement(statement, list);
                break;
            }
            case 6:
                value.node = add_statement(values[-1].node, statements_at(0));
                break;
            case 9:
                value.node = create_assign(locations[-2].first_line, values[-2].text, values[0].node);
                break;
            case 10:
                value.node = create_switch(locations[-6].first_line, values[-4].node, cases_at(-1), nullptr);
                break;
            case 11:
                value.node = create_switch(locations[-10].first_line, values[-8].node, cases_at(-5), values[-2].node);
                break;
            case 12:
                value.node = create_case_list();
                break;
            case 14: {
                auto* const entry = case_at(0);
                auto* const list = create_case_list();
                value.node = add_case(entry, list);
                break;
            }
            case 15:
                value.node = add_case(case_at(-1), cases_at(0));
                break;
            case 16:
                assign_case(-6, -5, -4, nullptr, -3, -1);
                break;
            case 17:
            case 18:
                assign_case(-8, -7, -6, values[-4].node, -3, -1);
                break;
            case 19:
                value.is_closing_bracket = false;
                break;
            case 20:
                value.is_closing_bracket = true;
                break;
            case 23:
                value.node = create_add(locations[-2].first_line, values[-2].node, values[0].node);
                break;
            case 24:
                value.node = create_sub(locations[-2].first_line, values[-2].node, values[0].node);
                break;
            case 26:
                value.node = create_mul(locations[-2].first_line, values[-2].node, values[0].node);
                break;
            case 27:
                value.node = create_div(locations[-2].first_line, values[-2].node, values[0].node);
                break;
            case 29:
                value.node = create_unary_minus(locations[-1].first_line, values[0].node);
                break;
            case 32:
                value.node = create_variable(locations[0].first_line, values[0].text);
                break;
            case 33:
                value = values[-1];
                break;
            case 35:
                value.node = create_const(locations[0].first_line, values[0].number);
                break;
            case 36:
                value.node = create_function(locations[-3].first_line, values[-3].text, parameters_at(-1));
                break;
            case 37:
                value.node = create_parameter_list();
                break;
            case 39: {
                auto* const parameter = values[0].node;
                auto* const list = create_parameter_list();
                value.node = add_parameter(parameter, list);
                break;
            }
            case 40:
                value.node = add_parameter(values[-2].node, parameters_at(0));
                break;
            default:
                break;
            }
        },
        [&](engine::nlvm::ParserLocation const& location, char const* message) { report_error(location.first_line, message); });
    return result;
}
}
