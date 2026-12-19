#include "engine/nlvm/vm_state.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/stack_trace_entry.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/renderer.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace engine::nlvm {
namespace {
constexpr std::uint32_t CODE_ALIGNMENT = 0x10;
}

RuntimeMethod::~RuntimeMethod() {
    if (code != nullptr && code != inline_code.data()) {
        free_aligned_elements(code);
    }
}

std::uint8_t* RuntimeMethod::allocate_code(std::uint32_t size) {
    if (code != nullptr && code != inline_code.data()) {
        free_aligned_elements(code);
    }
    code = nullptr;
    code_end = nullptr;
    if (size == 0) {
        return nullptr;
    }
    auto* allocated = inline_code.data();
    if (size > inline_code.size()) {
        allocated = static_cast<std::uint8_t*>(allocate_aligned_elements(CODE_ALIGNMENT, 1, size));
    }
    code = allocated;
    code_end = allocated + size;
    return allocated;
}

void RuntimeMethod::set_maximum_local_words(std::uint32_t words) {
    local_words = words;
    ASSERT(frame_words <= words);
    non_argument_local_words = words - frame_words;
}

std::uint32_t RuntimeMethod::code_size() const {
    return static_cast<std::uint32_t>(code_end - code);
}

bool RuntimeMethod::signature_is(char const* signature) const {
    return string_equals(reference.signature(), signature);
}

std::int32_t RuntimeMethod::line_at(std::uint32_t code_offset) const {
    if (line_table.size() <= code_offset) {
        return -1;
    }
    return line_table[code_offset];
}
}
