#pragma once

#include <cstdint>

namespace engine::nlvm {

enum class UnaryOperation {
    plus,
    minus,
    logical_not,
    complement,
};

enum class AdditiveOperation {
    add,
    subtract,
};

enum class MultiplicativeOperation {
    multiply,
    divide,
    modulo,
};

enum class ShiftOperation {
    shift_left,
    shift_right,
    unsigned_shift_right,
};

enum class BitwiseOperation {
    bitwise_or,
    bitwise_and,
    bitwise_xor,
};

enum class RelationalOperation {
    less,
    greater,
    less_equal,
    greater_equal,
};

enum class EqualityOperation {
    equal,
    not_equal,
};

enum class IncrementOperation {
    increment,
    decrement,
};

enum class AssignmentOperation {
    assign,
    multiply,
    divide,
    modulo,
    add,
    subtract,
    shift_left,
    shift_right,
    unsigned_shift_right,
    bitwise_and,
    bitwise_or,
    bitwise_xor,
};

}
