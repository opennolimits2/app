#include "nolimits/formula_element_ast.hpp"

#include "engine/allege.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/text_format.hpp"
#include "nolimits/formula_element_add_expr.hpp"
#include "nolimits/formula_element_assign_stmt.hpp"
#include "nolimits/formula_element_case_list.hpp"
#include "nolimits/formula_element_div_expr.hpp"
#include "nolimits/formula_element_expr.hpp"
#include "nolimits/formula_element_function_expr.hpp"
#include "nolimits/formula_element_mul_expr.hpp"
#include "nolimits/formula_element_param_list.hpp"
#include "nolimits/formula_element_stmt.hpp"
#include "nolimits/formula_element_sub_expr.hpp"
#include "nolimits/formula_element_switch_stmt.hpp"
#include "nolimits/formula_element_unary_minus_expr.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {

namespace {

enum class FunctionId {
    sine = 1,
    cosine = 2,
    tangent = 3,
    arc_sine = 4,
    arc_cosine = 5,
    arc_tangent = 6,
    arc_tangent_two = 7,
    minimum = 8,
    maximum = 9,
    square_root = 10,
    absolute = 11,
    power = 12,
    sign = 13,
    random = 14,
    integer = 15,
    logarithm = 16,
};

double evaluate_child(FormulaElementASTObject* object, FormulaSymbolTable* table) {
    return static_cast<FormulaElementExpr*>(object)->evaluate(table);
}

}

void execute_formula_object(FormulaElementASTObject* object, FormulaSymbolTable* table) {
    static_cast<FormulaElementStmt*>(object)->execute(table);
}

void FormulaElementAssignStmt::execute(FormulaSymbolTable* table) {
    if (!table->is_valid_symbol_index(variable_index)) {
        engine::Tools::intern_error("In formula element");
    }
    auto const value = evaluate_child(expression, table);
    table->symbols[variable_index].value = value;
}

double FormulaElementAddExpr::evaluate(FormulaSymbolTable* table) {
    auto const left_value = evaluate_child(left, table);
    return left_value + evaluate_child(right, table);
}

double FormulaElementSubExpr::evaluate(FormulaSymbolTable* table) {
    auto const left_value = evaluate_child(left, table);
    return left_value - evaluate_child(right, table);
}

double FormulaElementMulExpr::evaluate(FormulaSymbolTable* table) {
    auto const left_value = evaluate_child(left, table);
    return left_value * evaluate_child(right, table);
}

double FormulaElementDivExpr::evaluate(FormulaSymbolTable* table) {
    auto const left_value = evaluate_child(left, table);
    auto const right_value = evaluate_child(right, table);
    if (right_value != 0.0) {
        return left_value / right_value;
    }
    table->set_formula_error_text("Floating point exception in line %d: Division by zero", line);
    return 0.0;
}

double FormulaElementUnaryMinusExpr::evaluate(FormulaSymbolTable* table) {
    return -evaluate_child(operand, table);
}

void FormulaElementSwitchStmt::execute(FormulaSymbolTable* table) {
    auto const selected = evaluate_child(selector, table);
    auto matched = false;
    for (auto* const current : cases->cases) {
        auto const low_value = evaluate_child(current->low, table);
        if (current->high == nullptr) {
            if (selected == low_value) {
                execute_formula_object(current->body, table);
                matched = true;
            }
            continue;
        }
        auto const high_value = evaluate_child(current->high, table);
        auto lower = low_value;
        auto upper = high_value;
        auto lower_exclusive = current->low_exclusive;
        auto upper_exclusive = current->high_exclusive;
        if (high_value < low_value) {
            lower = high_value;
            upper = low_value;
            lower_exclusive = current->high_exclusive;
            upper_exclusive = current->low_exclusive;
        }
        auto lower_matches = lower_exclusive != 0 ? selected > lower : selected >= lower;
        auto upper_matches = upper_exclusive != 0 ? selected < upper : selected <= upper;
        if (lower_matches && upper_matches) {
            execute_formula_object(current->body, table);
            matched = true;
        }
    }
    if (matched) {
        return;
    }
    if (default_body != nullptr) {
        execute_formula_object(default_body, table);
    }
}

double FormulaElementFunctionExpr::evaluate(FormulaSymbolTable* table) {
    auto const function_id = static_cast<FunctionId>(function);
    auto const count_matches = [this](std::size_t expected) { return parameters->parameters.size() == expected; };
    auto const argument = [this](std::size_t index) { return parameters->parameters[index]; };
    auto const fail = [this, table](char const* format) {
        table->set_formula_error_text(format, line);
        return 0.0;
    };
    switch (function_id) {
    case FunctionId::sine:
        if (!count_matches(1)) {
            break;
        }
        return std::sin(evaluate_child(argument(0), table));
    case FunctionId::cosine:
        if (!count_matches(1)) {
            break;
        }
        return std::cos(evaluate_child(argument(0), table));
    case FunctionId::tangent:
        if (!count_matches(1)) {
            break;
        }
        return std::tan(evaluate_child(argument(0), table));
    case FunctionId::arc_sine: {
        if (!count_matches(1)) {
            break;
        }
        auto const value = evaluate_child(argument(0), table);
        if (!(value < -1.0) && !(value > 1.0)) {
            return std::asin(value);
        }
        return fail("Floating point exception in line %d: Argument of asin is out of range (-1...+1)");
    }
    case FunctionId::arc_cosine: {
        if (!count_matches(1)) {
            break;
        }
        auto const value = evaluate_child(argument(0), table);
        if (!(value < -1.0) && !(value > 1.0)) {
            return std::acos(value);
        }
        return fail("Floating point exception in line %d: Argument of acos is out of range (-1...+1)");
    }
    case FunctionId::arc_tangent:
        if (!count_matches(1)) {
            break;
        }
        return std::atan(evaluate_child(argument(0), table));
    case FunctionId::arc_tangent_two: {
        if (!count_matches(2)) {
            break;
        }
        auto const first = evaluate_child(argument(0), table);
        return std::atan2(first, evaluate_child(argument(1), table));
    }
    case FunctionId::minimum: {
        if (!count_matches(2)) {
            break;
        }
        auto const first = evaluate_child(argument(0), table);
        auto const second = evaluate_child(argument(1), table);
        return first < second ? first : second;
    }
    case FunctionId::maximum: {
        if (!count_matches(2)) {
            break;
        }
        auto const first = evaluate_child(argument(0), table);
        auto const second = evaluate_child(argument(1), table);
        return first > second ? first : second;
    }
    case FunctionId::square_root: {
        if (!count_matches(1)) {
            break;
        }
        auto const value = evaluate_child(argument(0), table);
        if (value < 0.0) {
            return fail("Floating point exception in line %d: Negative value not allowed");
        }
        return std::sqrt(value);
    }
    case FunctionId::absolute:
        if (!count_matches(1)) {
            break;
        }
        return std::fabs(evaluate_child(argument(0), table));
    case FunctionId::power: {
        if (!count_matches(2)) {
            break;
        }
        auto const base = evaluate_child(argument(0), table);
        if (base < 0.0) {
            return fail("Floating point exception in line %d: Negative value not allowed");
        }
        return std::pow(base, evaluate_child(argument(1), table));
    }
    case FunctionId::sign: {
        if (!count_matches(1)) {
            break;
        }
        auto const value = evaluate_child(argument(0), table);
        auto result = value > 0.0 ? 1.0 : 0.0;
        if (value < 0.0) {
            result = -1.0;
        }
        return result;
    }
    case FunctionId::random: {
        if (!count_matches(1)) {
            break;
        }
        auto const value = evaluate_child(argument(0), table);
        return value * engine::random_fraction();
    }
    case FunctionId::integer:
        if (!count_matches(1)) {
            break;
        }
        return std::floor(evaluate_child(argument(0), table));
    case FunctionId::logarithm: {
        if (!count_matches(1)) {
            break;
        }
        auto const value = evaluate_child(argument(0), table);
        if (value <= 0.0) {
            return fail("Floating point exception in line %d: Only positive values allowed for log()");
        }
        return std::log(value);
    }
    }
    engine::Tools::intern_error("In formula element");
}

}
