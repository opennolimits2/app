#include "engine/nlvm/print_stream_natives.hpp"

#include "engine/log_function.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/scoped_temp_string.hpp"

#include <cstdint>

namespace engine::nlvm::native::nlvm_::lang {
namespace {
enum class PrintStreamMode {
    standard_output = 1,
    error = 2,
};
}

LogLevel PrintStreamNatives::output_level(VMState* state, std::uint32_t stream) const {
    return static_cast<PrintStreamMode>(state->native_get_int_field(stream, &mode)) == PrintStreamMode::error ? LogLevel::error : LogLevel::notice;
}

void PrintStreamNatives::log_text(VMState* state, std::uint32_t stream, char const* format, VStringW& text) const {
    auto const* const characters = text.characters;
    auto const level = output_level(state, stream);
    log_leveled(level, format, characters);
}

void PrintStreamNatives::print_string(VMState* state, PrintFormats const& formats) const {
    auto const text_handle = state->native_pop_reference();
    auto const stream = state->native_pop_reference();
    if (text_handle == 0) {
        auto const level = output_level(state, stream);
        log_leveled(level, formats.null_text);
        return;
    }
    ScopedTempString text;
    state->native_get_string(text_handle, &text.string());
    text.string().remove_null_characters();
    log_text(state, stream, formats.text, text.string());
}

void PrintStreamNatives::print_int(VMState* state, PrintFormats const& formats) const {
    auto const value = state->native_pop_int();
    auto const stream = state->native_pop_reference();
    auto const level = output_level(state, stream);
    log_leveled(level, formats.integer, value);
}

void PrintStreamNatives::print_long(VMState* state, PrintFormats const& formats) const {
    auto const value = state->native_pop_long();
    auto const stream = state->native_pop_reference();
    ScopedTempString text;
    text.string().assign_long_text(value);
    log_text(state, stream, formats.text, text.string());
}

void PrintStreamNatives::print_double(VMState* state, PrintFormats const& formats) const {
    auto const value = state->native_pop_double();
    auto const stream = state->native_pop_reference();
    ScopedTempString text;
    text.string().assign_double_text(value);
    log_text(state, stream, formats.text, text.string());
}

void PrintStreamNatives::print_float(VMState* state, PrintFormats const& formats) const {
    auto const value = state->native_pop_float();
    auto const stream = state->native_pop_reference();
    ScopedTempString text;
    text.string().assign_float_text(value);
    log_text(state, stream, formats.text, text.string());
}

void PrintStreamNatives::print_boolean(VMState* state, PrintFormats const& formats) const {
    auto const value = state->native_pop_int();
    auto const stream = state->native_pop_reference();
    auto const* const text = value == 0 ? L"false" : L"true";
    auto const level = output_level(state, stream);
    log_leveled(level, formats.text, text);
}

void PrintStreamNatives::print_character(VMState* state, PrintFormats const& formats) const {
    auto const value = state->native_pop_int();
    auto const stream = state->native_pop_reference();
    auto const level = output_level(state, stream);
    log_leveled(level, formats.character, value);
}

void PrintStreamNatives::print_character_array(VMState* state, PrintFormats const& formats) const {
    auto const array_handle = state->native_pop_reference();
    auto const stream = state->native_pop_reference();
    if (array_handle == 0) {
        auto const level = output_level(state, stream);
        log_leveled(level, formats.null_text);
        return;
    }
    ScopedTempString text;
    state->native_get_char_array_string(array_handle, &text.string());
    text.string().remove_null_characters();
    log_text(state, stream, formats.text, text.string());
}
}

namespace engine::nlvm {
namespace {
using native::nlvm_::lang::PrintStreamNatives;
}

namespace native::nlvm_::lang {
PrintStreamNatives::PrintStreamNatives() {
    mode.initialize();
}
}
}
