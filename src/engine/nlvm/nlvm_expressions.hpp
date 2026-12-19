#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/nlvm_operations.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include "engine/nlvm/nlvm_assembler.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <typeinfo>
#include <vector>

namespace engine::nlvm {
struct Compiler;

enum class NumericConversion;

struct ConstantNumber {
    std::int32_t integer = 0;
    std::int64_t long_integer = 0;
    float single = 0;
    double wide = 0;

    std::uint8_t boolean() const {
        return static_cast<std::uint8_t>(integer);
    }

    std::uint16_t character() const {
        return static_cast<std::uint16_t>(integer);
    }

    bool fits(NumericConversion conversion) const;
};

struct ConstantValue {
    ConstantNumber number;
    std::string text;
    bool references_field = false;
};

struct ExpressionListView;

enum class StringAppendResult {
    appended,
    failed,
    not_applicable,
};

enum class IntegerOperands {
    both_variable,
    zero_on_left,
    zero_on_right,
};

enum class EqualityOperands {
    none,
    boolean,
    integer,
    single,
    wide,
    long_integer,
    reference,
};

enum class CompoundFlow {
    integer,
    long_integer,
    single,
    wide,
};

enum class NumericConversion {
    byte_to_int,
    short_to_int,
    char_to_int,
    double_to_int,
    float_to_int,
    long_to_int,
    byte_to_short,
    int_to_short,
    char_to_short,
    int_to_byte,
    short_to_byte,
    char_to_byte,
    int_to_char,
    short_to_char,
    byte_to_char,
    float_to_double,
    int_to_double,
    short_to_double,
    byte_to_double,
    char_to_double,
    long_to_double,
    int_to_float,
    short_to_float,
    byte_to_float,
    char_to_float,
    double_to_float,
    long_to_float,
    int_to_long,
    byte_to_long,
    short_to_long,
    char_to_long,
    float_to_long,
    double_to_long,
};

bool same_name(NameView const* first, NameView const* second);
}
