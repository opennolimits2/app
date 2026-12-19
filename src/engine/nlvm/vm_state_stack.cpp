#include "engine/nlvm/vm_state.hpp"

#include <cstdint>
#include <string>

namespace engine::nlvm {

void throw_runtime_exception_with_text(VMState const* state, std::uint8_t const* instruction_pointer, std::string const& text) {
    throw_runtime_exception(state, instruction_pointer, text.c_str());
}

void throw_illegal_argument_exception(NativeContext const* context, char const* message) {
    std::string text = "IllegalArgumentException";
    if (message != nullptr && message[0] != '\0') {
        text.append(": ");
        text.append(message);
    }
    auto const* const state = context->state;
    if (state == nullptr) {
        throw_runtime_exception_with_text(nullptr, nullptr, text);
    }
    throw_runtime_exception_with_text(state, state->instruction_pointer, text);
}

void throw_native_error(NativeContext const* context, char const* message) {
    throw_runtime_exception_at_current_instruction(context->state, message);
}
}
