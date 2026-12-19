#include "engine/nlvm/stack_trace_entry.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::nlvm {
namespace {
constexpr std::size_t MAXIMUM_STACK_TRACE_ENTRIES = 0x3e8;
constexpr std::uint32_t native_or_hidden_method_flags = 0x41;
constexpr std::uint32_t flag_bit_fourteen_mask = 0x4000;

void append_native_frame(std::vector<StackTraceEntry>& trace, RuntimeMethod const* method) {
    if (method == nullptr) {
        return;
    }
    auto& entry = trace.emplace_back();
    entry.class_name = method->owner->name;
    entry.method_name = method->reference.name();
    entry.signature = method->reference.signature();
    entry.flags = method->flags;
    entry.is_public = true;
    entry.system_class = true;
}

void append_frame(std::vector<StackTraceEntry>& trace, RuntimeMethod const* method, std::int32_t line) {
    if (method == nullptr) {
        return;
    }
    auto const* const owner = method->owner;
    auto& entry = trace.emplace_back();
    entry.class_name = owner->name;
    entry.method_name = method->reference.name();
    entry.signature = method->reference.signature();
    entry.flags = method->flags;
    entry.is_public = (method->flags & 1) != 0;
    entry.system_class = owner->system_class;
    entry.source_file = owner->source_file;
    entry.flag_bit_fourteen = (method->flags & flag_bit_fourteen_mask) != 0;
    entry.line = line;
}
}

std::int32_t VMState::line_number_at(RuntimeMethod const* method, std::uint8_t const* instruction) {
    if (method == nullptr || instruction == nullptr) {
        return -1;
    }
    if (((method->flags >> 8) & native_or_hidden_method_flags) != 0) {
        return -1;
    }
    if (method->code > instruction) {
        return -1;
    }
    if (method->code_end < instruction) {
        return -1;
    }
    auto const offset = instruction - method->code;
    return method->line_at(static_cast<std::uint32_t>(offset - (offset > 0 ? 1 : 0)));
}

std::string MethodReference::name() const {
    std::string result;
    result.reserve(key.size());
    for (auto const character : key) {
        if (character == ' ') {
            break;
        }
        result.push_back(character);
    }
    return result;
}

std::string MethodReference::signature() const {
    std::string result;
    result.reserve(key.size());
    auto const separator = key.find(' ');
    if (separator == std::string::npos) {
        return result;
    }
    for (auto index = separator + 1; index < key.size(); ++index) {
        result.push_back(key[index]);
    }
    return result;
}

void VMState::collect_stack_trace(std::vector<StackTraceEntry>* trace, std::uint8_t const* instruction_pointer) const {
    trace->clear();
    if (native_method != nullptr) {
        append_native_frame(*trace, native_method);
    }
    if (method != nullptr) {
        append_frame(*trace, method, line_number_at(method, instruction_pointer));
    }
    for (auto frame = frames.rbegin(); frame != frames.rend(); ++frame) {
        append_frame(*trace, frame->method, line_number_at(frame->method, frame->instruction_pointer));
        if (trace->size() >= MAXIMUM_STACK_TRACE_ENTRIES) {
            return;
        }
    }
}
}
