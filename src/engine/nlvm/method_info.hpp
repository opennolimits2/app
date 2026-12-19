#pragma once

#include "engine/nlvm/method_extras.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct File;
struct FilePath;
}

namespace engine::nlvm {
struct ClassFile;

struct MethodInfo {
    ClassFile* class_file;
    std::uint32_t modifiers;
    std::byte* code_begin = nullptr;
    std::byte* code_end = nullptr;
    std::string name;
    std::string descriptor;
    std::vector<std::string> parameter_types;
    std::int32_t max_local_words = 0;
    std::int32_t local_words = 0;
    std::int32_t max_stack_words = 0;
    std::int32_t parameter_words = 0;
    alignas(16) std::array<std::byte, 0x10> inline_code;
    std::vector<std::int32_t> line_numbers;
    MethodExtras extras;

    MethodInfo(ClassFile* owner, std::string const& method_name, std::string const& method_descriptor, std::uint32_t method_modifiers,
               std::vector<std::string> const* parameter_names, MethodExtras const* method_extras);
    MethodInfo(MethodInfo const&) = delete;
    MethodInfo& operator=(MethodInfo const&) = delete;
    ~MethodInfo();
    void set_max_local_words(std::int32_t words);
    std::byte* allocate_code(std::uint32_t size);
    void write_method_parameters(File* file, ClassFile const* documented_class, FilePath const* output_directory) const;
};
}
