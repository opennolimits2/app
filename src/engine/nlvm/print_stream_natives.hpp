#pragma once

#include "engine/nlvm/nlvm_native.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm::native::nlvm_::lang {
struct PrintStreamNatives : NativeMethodObject {
    struct PrintFormats {
        char const* text;
        char const* integer;
        char const* character;
        char const* null_text;
    };

    PrintStreamNatives();
    void resolve_fields(VirtualMachine* machine) override;
    LogLevel output_level(VMState* state, std::uint32_t stream) const;
    void log_text(VMState* state, std::uint32_t stream, char const* format, VStringW& text) const;
    void print_string(VMState* state, PrintFormats const& formats) const;
    void print_int(VMState* state, PrintFormats const& formats) const;
    void print_long(VMState* state, PrintFormats const& formats) const;
    void print_double(VMState* state, PrintFormats const& formats) const;
    void print_float(VMState* state, PrintFormats const& formats) const;
    void print_boolean(VMState* state, PrintFormats const& formats) const;
    void print_character(VMState* state, PrintFormats const& formats) const;
    void print_character_array(VMState* state, PrintFormats const& formats) const;
    void print_object(VMState* state, PrintFormats const& formats) const;

    NativeField mode;
};
}
