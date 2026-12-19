#include "engine/runtime_exception.hpp"

#include <stdexcept>
#include <string>

namespace engine {

RuntimeException::RuntimeException(char const* message, bool capture_stack_trace) : std::runtime_error(message) {
    if (capture_stack_trace) {
        capture_call_stack();
    }
}

RuntimeException::RuntimeException(std::string const& message, bool capture_stack_trace) : std::runtime_error(message) {
    if (capture_stack_trace) {
        capture_call_stack();
    }
}

void throw_runtime_exception(char const* message) {
    throw RuntimeException(message, true);
}

void throw_runtime_exception(std::string const& message) {
    throw RuntimeException(message, true);
}

}
