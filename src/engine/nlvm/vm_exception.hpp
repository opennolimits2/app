#pragma once

#include "engine/file_path.hpp"
#include "engine/flags.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>
#include <vector>

namespace engine::nlvm {
enum class AccessFlag {
    public_access = 1u << 0,
    private_access = 1u << 1,
    protected_access = 1u << 2,
    static_access = 1u << 3,
    final_access = 1u << 4,
    synchronized_access = 1u << 5,
    volatile_access = 1u << 6,
    transient_access = 1u << 7,
    native_access = 1u << 8,
    abstract_access = 1u << 10,
    strict_access = 1u << 11,
};
}

template <>
inline constexpr bool is_flag_enum<engine::nlvm::AccessFlag> = true;

namespace engine::nlvm {

struct VMState;

struct StackTraceEntry {
    std::string class_name;
    std::string method_name;
    std::string descriptor;
    FilePath source_file;
    std::uint32_t access_flags = 0;
    std::int32_t line = -1;
    bool is_native = false;
    bool without_source_location = false;
    bool compiler_generated = false;
};

struct VMRuntimeException : std::exception {
    VMRuntimeException(char const* name, VMState const* state, std::uint8_t const* instruction_pointer);
    explicit VMRuntimeException(std::int32_t code);
    ~VMRuntimeException() override;
    char const* what() const noexcept override;

    std::vector<StackTraceEntry> stack_trace;
    std::string message;
    std::int32_t exit_code = 0;
    bool is_exit = false;
};

std::string method_description(char const* class_name, char const* method_name, char const* descriptor, std::uint32_t access_flags);

template <typename Body, typename Handler>
void catching_runtime_exception(Body&& body, Handler&& handler) {
    try {
        body();
    } catch (VMRuntimeException& exception) {
        handler(exception);
    }
}

}
