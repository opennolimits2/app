#include "engine/nlvm/constant_char_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/v_string_w.hpp"
#include "engine/wide_string.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::nlvm {
ConstantCharExpressionView::ConstantCharExpressionView(SourceLocation const& location, Symbol* initial_symbol)
    : ExpressionView(location), symbol(IntrusivePointer<Symbol>::retained(initial_symbol)) {}

bool ConstantCharExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    std::string unescaped;
    auto const& literal = symbol->name;
    auto const quoted_without_line_breaks = [&literal]() {
        if (literal.size() < 3 || literal.front() != '\'' || literal.back() != '\'') {
            return false;
        }
        for (std::size_t index = 1; index + 1 < literal.size(); ++index) {
            auto const character = static_cast<std::uint8_t>(literal[index]);
            if (character == '\t' || character == '\n' || character == '\r') {
                return false;
            }
        }
        return true;
    };
    if (quoted_without_line_breaks()) {
        if (!compiler->unescape_literal(location, literal.c_str(), &unescaped)) {
            return is_value;
        }
        std::size_t decoded_length = 0;
        {
            TempStringTemplate<256> wide;
            wide.assign_utf8_string(unescaped);
            decoded_length = wide.length;
            if (decoded_length == 3) {
                is_value = true;
                value = static_cast<std::uint16_t>(wide.characters[1]);
                value_type.set_descriptor(compiler->char_type_name);
                checked = true;
            }
        }
        if (decoded_length == 3) {
            return is_value;
        }
    }
    std::string text = literal;
    for (std::size_t index = 0; index < text.size(); ++index) {
        if (text[index] == '\n') {
            text.resize(index, '\0');
            break;
        }
    }
    compiler->add_error(CompilerMessageCode::syntax_error_with_text, text.c_str(), location);
    return is_value;
}

void ConstantCharExpressionView::compute_constant_value(Compiler*, ConstantValue* constant) const {
    constant->number.integer = value;
}

bool ConstantCharExpressionView::generate_push_value_code(Compiler*, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    return assembler->add_push_int(value, location);
}
}
