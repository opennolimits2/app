#pragma once

#include <stdexcept>
#include <string>
#include <vector>

namespace engine {
struct RuntimeException : std::runtime_error {
    std::vector<std::string> stack_trace;

    RuntimeException(char const* message, bool capture_stack_trace);
    RuntimeException(std::string const& message, bool capture_stack_trace);
    ~RuntimeException() override = default;

private:
    void capture_call_stack();
};

[[noreturn]] void throw_runtime_exception(char const* message);
[[noreturn]] void throw_runtime_exception(std::string const& message);
}
