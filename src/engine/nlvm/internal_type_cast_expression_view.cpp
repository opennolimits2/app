#include "engine/nlvm/internal_type_cast_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cstdint>

namespace engine::nlvm {
bool InternalTypeCastExpressionView::requires_this() const {
    return operand->requires_this();
}

InternalTypeCastExpressionView::InternalTypeCastExpressionView(SourceLocation const& location, ExpressionView* cast_operand,
                                                               NumericConversion cast_conversion)
    : ExpressionView(location), operand(cast_operand), numeric_conversion(cast_conversion) {
}

bool InternalTypeCastExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    static constexpr std::array<IntermediateOpCode, 0x1e> CONVERSION_OPCODES = {
        IntermediateOpCode::convert_double_to_int,   IntermediateOpCode::convert_float_to_int,   IntermediateOpCode::convert_long_to_int,
        IntermediateOpCode::int_to_short,            IntermediateOpCode::int_to_short,           IntermediateOpCode::int_to_short,
        IntermediateOpCode::int_to_byte,             IntermediateOpCode::int_to_byte,            IntermediateOpCode::int_to_byte,
        IntermediateOpCode::int_to_char,             IntermediateOpCode::int_to_char,            IntermediateOpCode::int_to_char,
        IntermediateOpCode::convert_float_to_double, IntermediateOpCode::convert_int_to_double,  IntermediateOpCode::convert_int_to_double,
        IntermediateOpCode::convert_int_to_double,   IntermediateOpCode::convert_int_to_double,  IntermediateOpCode::convert_long_to_double,
        IntermediateOpCode::convert_int_to_float,    IntermediateOpCode::convert_int_to_float,   IntermediateOpCode::convert_int_to_float,
        IntermediateOpCode::convert_int_to_float,    IntermediateOpCode::convert_double_to_float, IntermediateOpCode::convert_long_to_float,
        IntermediateOpCode::convert_int_to_long,     IntermediateOpCode::convert_int_to_long,    IntermediateOpCode::convert_int_to_long,
        IntermediateOpCode::convert_int_to_long,     IntermediateOpCode::convert_float_to_long,  IntermediateOpCode::convert_double_to_long};
    if (!is_value) {
        return false;
    }
    if (generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    auto const pushed = operand->generate_push_value_code(compiler, assembler);
    auto const index = static_cast<std::uint32_t>(numeric_conversion) - 3;
    if (index > 0x1d) {
        return pushed;
    }
    assembler->append_command(CONVERSION_OPCODES[index], nullptr, location);
    return pushed;
}

bool InternalTypeCastExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (!operand->check_rvalue(compiler)) {
        return is_value;
    }
    checked = operand->checked;
    if (numeric_conversion > NumericConversion::double_to_long) {
        compiler->add_internal_error("unknown conversion mode (nl3d::nlvm::InternalTypeCastExpression::checkValue)", location);
        return is_value;
    }
    value_type.set_descriptor(compiler->conversion_result_name(numeric_conversion));
    is_value = true;
    return is_value;
}

void InternalTypeCastExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    operand->compute_constant_value(compiler, constant);
    auto& number = constant->number;
    switch (numeric_conversion) {
    case NumericConversion::byte_to_int:
        number.integer = static_cast<std::int8_t>(number.boolean());
        return;
    case NumericConversion::short_to_int:
        number.integer = static_cast<std::int16_t>(number.character());
        return;
    case NumericConversion::char_to_int:
        number.integer = number.character();
        return;
    case NumericConversion::double_to_int:
        number.integer = double_to_int(number.wide);
        return;
    case NumericConversion::float_to_int:
        number.integer = float_to_int(number.single);
        return;
    case NumericConversion::long_to_int:
        number.integer = static_cast<std::int32_t>(number.long_integer);
        return;
    case NumericConversion::byte_to_short:
    case NumericConversion::byte_to_char:
        number.integer = static_cast<std::uint16_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(number.boolean())));
        return;
    case NumericConversion::int_to_short:
    case NumericConversion::int_to_char:
        number.integer = static_cast<std::uint16_t>(number.integer);
        return;
    case NumericConversion::char_to_short:
    case NumericConversion::short_to_byte:
    case NumericConversion::char_to_byte:
    case NumericConversion::short_to_char:
        return;
    case NumericConversion::int_to_byte:
        number.integer = static_cast<std::uint8_t>(number.integer);
        return;
    case NumericConversion::float_to_double:
        number.wide = static_cast<double>(number.single);
        return;
    case NumericConversion::int_to_double:
        number.wide = static_cast<double>(number.integer);
        return;
    case NumericConversion::short_to_double:
        number.wide = static_cast<double>(static_cast<std::int16_t>(number.character()));
        return;
    case NumericConversion::byte_to_double:
        number.wide = static_cast<double>(static_cast<std::int8_t>(number.boolean()));
        return;
    case NumericConversion::char_to_double:
        number.wide = static_cast<double>(number.character());
        return;
    case NumericConversion::long_to_double:
        number.wide = static_cast<double>(number.long_integer);
        return;
    case NumericConversion::int_to_float:
        number.single = static_cast<float>(number.integer);
        return;
    case NumericConversion::short_to_float:
        number.single = static_cast<float>(static_cast<std::int16_t>(number.character()));
        return;
    case NumericConversion::byte_to_float:
        number.single = static_cast<float>(static_cast<std::int8_t>(number.boolean()));
        return;
    case NumericConversion::char_to_float:
        number.single = static_cast<float>(number.character());
        return;
    case NumericConversion::double_to_float:
        number.single = static_cast<float>(number.wide);
        return;
    case NumericConversion::long_to_float:
        number.single = static_cast<float>(number.long_integer);
        return;
    case NumericConversion::int_to_long:
        number.long_integer = static_cast<std::int64_t>(number.integer);
        return;
    case NumericConversion::byte_to_long:
        number.long_integer = static_cast<std::int64_t>(static_cast<std::int8_t>(number.boolean()));
        return;
    case NumericConversion::short_to_long:
        number.long_integer = static_cast<std::int64_t>(static_cast<std::int16_t>(number.character()));
        return;
    case NumericConversion::char_to_long:
        number.long_integer = static_cast<std::int64_t>(number.character());
        return;
    case NumericConversion::float_to_long:
        number.long_integer = float_to_long(number.single);
        return;
    case NumericConversion::double_to_long:
        number.long_integer = double_to_long(number.wide);
        return;
    default:
        compiler->add_internal_error("unknown conversion mode (nl3d::nlvm::InternalTypeCastExpression::computeConstRValue)", location);
        return;
    }
}
}
