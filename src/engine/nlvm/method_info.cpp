#include "engine/nlvm/method_info.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/nlvm/class_file.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/nlvm_references.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::nlvm {
namespace {
constexpr std::uint32_t INLINE_CODE_SIZE = 0x10;

constexpr std::uint32_t CODE_ALIGNMENT = 0x10;

constexpr std::uint32_t static_modifier = 0x8;
}

MethodInfo::MethodInfo(ClassFile* owner, std::string const& method_name, std::string const& method_descriptor, std::uint32_t method_modifiers,
                       std::vector<std::string> const* parameter_names, MethodExtras const* method_extras)
    : class_file(owner), modifiers(method_modifiers), name(method_name), descriptor(method_descriptor), parameter_types(*parameter_names),
      extras(*method_extras) {
    std::vector<char> signature_types;
    auto const has_this = (method_modifiers & static_modifier) == 0;
    parameter_words = parse_method_signature(has_this, descriptor.c_str(), &signature_types, nullptr, nullptr);
}

MethodInfo::~MethodInfo() {
    if (code_begin != nullptr && code_begin != inline_code.data()) {
        free_aligned_elements(code_begin);
    }
}

void MethodInfo::set_max_local_words(std::int32_t words) {
    max_local_words = words;
    ASSERT(static_cast<std::uint32_t>(parameter_words) <= static_cast<std::uint32_t>(words));
    local_words = words - parameter_words;
}

std::byte* MethodInfo::allocate_code(std::uint32_t size) {
    auto* const inline_buffer = inline_code.data();
    if (code_begin != nullptr && code_begin != inline_buffer) {
        free_aligned_elements(code_begin);
    }
    code_begin = nullptr;
    code_end = nullptr;
    if (size == 0) {
        return nullptr;
    }
    auto* code = inline_buffer;
    if (size > INLINE_CODE_SIZE) {
        code = static_cast<std::byte*>(allocate_aligned_elements(CODE_ALIGNMENT, 1, size));
    }
    code_begin = code;
    code_end = code + size;
    return code;
}
}
