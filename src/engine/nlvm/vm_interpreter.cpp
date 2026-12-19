#include "engine/nlvm/vm_state.hpp"

#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/vm_exception.hpp"
#include "engine/nlvm/vm_native_full_run_method.hpp"
#include "engine/nlvm/vm_native_stack_run_method.hpp"

#include <cmath>
#include <cstdint>
#include <string>

namespace engine::nlvm {

std::int32_t double_to_int(double value) {
    if (std::isnan(value)) {
        return 0;
    }
    if (value >= 2147483647.0) {
        return 0x7fffffff;
    }
    if (value <= -2147483648.0) {
        return std::int32_t{-0x7fffffff - 1};
    }
    return static_cast<std::int32_t>(value);
}

std::int32_t float_to_int(float value) {
    if (std::isnan(value)) {
        return 0;
    }
    if (value >= 2147483648.0f) {
        return 0x7fffffff;
    }
    if (value <= -2147483648.0f) {
        return std::int32_t{-0x7fffffff - 1};
    }
    return static_cast<std::int32_t>(value);
}

std::int64_t double_to_long(double value) {
    if (std::isnan(value)) {
        return 0;
    }
    if (value >= 9223372036854775808.0) {
        return 0x7fffffffffffffff;
    }
    if (value <= -9223372036854775808.0) {
        return std::int64_t{-0x7fffffffffffffff - 1};
    }
    return static_cast<std::int64_t>(value);
}

std::int64_t float_to_long(float value) {
    if (std::isnan(value)) {
        return 0;
    }
    if (value >= 9223372036854775808.0f) {
        return 0x7fffffffffffffff;
    }
    if (value <= -9223372036854775808.0f) {
        return std::int64_t{-0x7fffffffffffffff - 1};
    }
    return static_cast<std::int64_t>(value);
}

std::int64_t shift_right_long(std::int64_t value, std::int64_t shift) {
    auto const amount = static_cast<std::uint32_t>(shift) & 63;
    auto const logical = static_cast<std::uint64_t>(value) >> amount;
    if (value >= 0) {
        return static_cast<std::int64_t>(logical);
    }
    auto const filled = ~std::uint64_t{0} << ((0u - amount) & 63);
    return static_cast<std::int64_t>(filled | static_cast<std::uint64_t>(value >> amount));
}

void throw_runtime_exception(VMState const* state, std::uint8_t const* instruction_pointer, char const* name) {
    throw VMRuntimeException(name, state, instruction_pointer);
}

void throw_runtime_exception_at_current_instruction(VMState const* state, char const* name) {
    if (state == nullptr) {
        throw_runtime_exception(nullptr, nullptr, name);
    }
    throw_runtime_exception(state, state->instruction_pointer, name);
}

char const* null_pointer_exception_name() {
    return "NullPointerException";
}

char const* array_index_out_of_bounds_exception_name() {
    return "ArrayIndexOutOfBoundsException";
}

char const* array_store_exception_name() {
    return "ArrayStoreException";
}

char const* index_out_of_bounds_exception_name() {
    return "IndexOutOfBoundsException";
}

char const* abstract_method_error_name() {
    return "AbstractMethodError";
}

char const* incompatible_class_change_error_name() {
    return "IncompatibleClassChangeError";
}

char const* out_of_memory_error_name() {
    return "OutOfMemoryError";
}

char const* out_of_memory_in_collection_error_name() {
    return "OutOfMemoryError: GC";
}

std::uint8_t const* return_to_native_instruction() {
    static constexpr std::uint8_t INSTRUCTION = 0xcc;
    return &INSTRUCTION;
}

void invoke_bytecode_method(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
}

void invoke_native_full_run_method(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->stack_run_method->run(state);
    state->native_method = nullptr;
}

void invoke_native_run_function(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    method->native_function(state);
    state->native_method = nullptr;
}

void invoke_native_full_run_method_in_frame(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    method->full_run_method->run(state);
}

void invoke_native_run_function_in_frame(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    method->native_function(state);
}

void trivial_receiver_method(VMState* state, RuntimeMethod const*) {
    *state->type_slot(state->stack_top) = StackSlotType::value;
    --state->stack_top;
}

void trivial_receiver_and_argument_method(VMState* state, RuntimeMethod const*) {
    --state->stack_top;
    *state->type_slot(state->stack_top) = StackSlotType::value;
    --state->stack_top;
}

void trivial_true_method(VMState* state, RuntimeMethod const*) {
    auto* const top = state->stack_top;
    *state->type_slot(top) = StackSlotType::value;
    *top = 1;
    state->stack_top = top;
}

void trivial_false_method(VMState* state, RuntimeMethod const*) {
    auto* const top = state->stack_top;
    *state->type_slot(top) = StackSlotType::value;
    *top = 0;
    state->stack_top = top;
}

void trivial_word_getter(VMState* state, RuntimeMethod const* method) {
    *state->type_slot(state->stack_top) = StackSlotType::value;
    auto* const top = state->stack_top;
    auto const handle = *top;
    state->stack_top = top - 1;
    if (handle == 0) {
        state->throw_null_pointer_exception(state->instruction_pointer);
    }
    *top = state->object_words(handle)[method->field_word];
    state->stack_top = top;
}

void trivial_reference_getter(VMState* state, RuntimeMethod const* method) {
    auto* const top = state->stack_top;
    auto const handle = *top;
    if (handle == 0) {
        state->throw_null_pointer_exception(state->instruction_pointer);
    }
    *top = state->object_words(handle)[method->field_word];
}

}
