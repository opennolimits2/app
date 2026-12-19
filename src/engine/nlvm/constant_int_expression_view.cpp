#include "engine/nlvm/constant_int_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine::nlvm {
bool ConstantIntExpressionView::is_long_type(TypeInfo const* type) {
    if (type->type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& descriptor = type->descriptor->name;
    return descriptor.size() == 1 && descriptor[0] == 'J';
}

void ConstantIntExpressionView::compute_constant_value(Compiler*, ConstantValue* constant) const {
    if (is_long_type(&value_type)) {
        constant->number.long_integer = value;
        return;
    }
    constant->number.integer = static_cast<std::int32_t>(value);
}

bool ConstantIntExpressionView::generate_push_value_code(Compiler*, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (is_long_type(&value_type)) {
        return assembler->add_push_long(value, location);
    }
    return assembler->add_push_int(static_cast<std::int32_t>(value), location);
}

namespace {
struct LiteralNumber {
    std::uint64_t accumulated = 0;
    bool leading = true;
};

bool exceeds(LiteralNumber const& number, std::int64_t limit) {
    return !number.leading && static_cast<std::int64_t>(number.accumulated) > limit;
}
}

bool ConstantIntExpressionView::parse_octal_literal(char const* text, std::int64_t limit, std::uint64_t& accumulated) {
    LiteralNumber number;
    auto const* cursor = reinterpret_cast<std::uint8_t const*>(text);
    auto character = *cursor++;
    if (character == 0) {
        accumulated = 0;
        return true;
    }
    for (;;) {
        if (is_suffix(character)) {
            break;
        }
        if (exceeds(number, limit)) {
            return false;
        }
        if (character == 0x30) {
            if (!number.leading) {
                number.accumulated <<= 3;
            }
        } else if (static_cast<std::uint8_t>(character - 0x31) <= 6) {
            number.accumulated = (number.accumulated << 3) + (character - 0x30);
            number.leading = false;
        }
        character = *cursor++;
        if (character == 0) {
            break;
        }
    }
    accumulated = number.accumulated;
    return true;
}

bool ConstantIntExpressionView::parse_hexadecimal_literal(char const* text, std::int64_t limit, std::uint64_t& accumulated) {
    LiteralNumber number;
    auto const* cursor = reinterpret_cast<std::uint8_t const*>(text) + 2;
    auto character = *cursor++;
    if (character == 0) {
        accumulated = 0;
        return true;
    }
    for (;;) {
        if (is_suffix(character)) {
            break;
        }
        if (exceeds(number, limit)) {
            return false;
        }
        if (character == 0x30) {
            if (!number.leading) {
                number.accumulated <<= 4;
            }
        } else {
            std::uint32_t digit = 0;
            auto is_digit = true;
            if (static_cast<std::uint8_t>(character - 0x31) < 9) {
                digit = character - 0x30;
            } else if (static_cast<std::uint8_t>(character - 0x41) < 6) {
                digit = character - 0x37;
            } else if (static_cast<std::uint8_t>(character - 0x61) <= 5) {
                digit = character - 0x57;
            } else {
                is_digit = false;
            }
            if (is_digit) {
                number.accumulated = (number.accumulated << 4) + digit;
                number.leading = false;
            }
        }
        character = *cursor++;
        if (character == 0) {
            break;
        }
    }
    accumulated = number.accumulated;
    return true;
}

bool ConstantIntExpressionView::parse_decimal_literal(char const* text, std::int64_t limit, bool is_negated, std::uint64_t& accumulated) {
    auto const* cursor = reinterpret_cast<std::uint8_t const*>(text);
    auto character = *cursor++;
    if (character == 0) {
        accumulated = 0;
        return true;
    }
    std::uint64_t number = 0;
    for (;;) {
        if (is_suffix(character)) {
            break;
        }
        if (character == 0x30) {
            if (static_cast<std::int64_t>(number) > limit) {
                return false;
            }
            number *= 10;
        } else if (static_cast<std::uint8_t>(character - 0x31) <= 8) {
            if (static_cast<std::int64_t>(number) > limit) {
                return false;
            }
            if (static_cast<std::int64_t>(number) == limit && character > (is_negated ? 0x38 : 0x37)) {
                return false;
            }
            number = number * 10 + (character - 0x30);
        }
        character = *cursor++;
        if (character == 0) {
            break;
        }
    }
    accumulated = number;
    return true;
}

ConstantIntExpressionView::ConstantIntExpressionView(SourceLocation const& location, std::int32_t initial_base, Symbol* initial_symbol)
    : ExpressionView(location), symbol(IntrusivePointer<Symbol>::retained(initial_symbol)), base(initial_base) {}

bool ConstantIntExpressionView::check(Compiler* compiler) {
    if (checked) {
        return checked;
    }
    if (resolve_failed) {
        return checked;
    }
    if (check_rvalue(compiler)) {
        return checked;
    }
    resolve_failed = true;
    return checked;
}
}
