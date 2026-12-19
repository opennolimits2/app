#pragma once

#include "engine/benaphore.hpp"
#include "engine/file_path.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace engine::nlvm {
struct ConstantPool {
    static constexpr std::size_t MAX_ENTRIES = 0x10000;

    std::vector<std::shared_ptr<ConstantInfo>> entries;

    std::uint16_t find_or_add_utf8(char const* text);
    std::uint16_t find_or_add_utf8_string(std::string const& text);
    std::uint16_t find_or_add_string(std::uint16_t utf8_index);
    std::uint16_t find_or_add_class(std::uint16_t name_index);
    std::uint16_t find_or_add_name_and_type(std::uint16_t name_index, std::uint16_t descriptor_index);
    std::uint16_t find_or_add_special_method_reference(std::uint16_t class_index, std::uint16_t name_and_type_index);
    std::uint16_t find_or_add_virtual_method_reference(std::uint16_t class_index, std::uint16_t name_and_type_index);
    std::uint16_t find_or_add_static_field_reference(std::uint16_t class_index, std::uint16_t name_and_type_index);
    std::uint16_t find_or_add_instance_field_reference(std::uint16_t class_index, std::uint16_t name_and_type_index);
    std::uint16_t find_or_add_static_method_reference(std::uint16_t class_index, std::uint16_t name_and_type_index);
    std::uint16_t find_or_add_interface_method_reference(std::uint16_t class_index, std::uint16_t name_and_type_index);
    std::uint16_t find_or_add_integer(std::int32_t value);
    std::uint16_t find_or_add_long(std::int64_t value);
    std::uint16_t find_or_add_float(float value);
    std::uint16_t find_or_add_double(double value);
    std::uint16_t find_or_add_method_reference(std::uint16_t class_index, std::uint16_t name_and_type_index, bool for_special_call);
    template <typename Info, typename Cache, typename Key, typename Initialize>
    static std::shared_ptr<ConstantInfo> intern(Cache& cache, Benaphore& lock, Key const& key, Initialize initialize);

private:
    template <typename Matches, typename Create>
    std::uint16_t find_or_add(Matches matches, Create create);
    template <typename Create>
    std::uint16_t find_or_add_utf8_text(std::string_view text, Create create);
    template <typename Info, ConstantPoolTag tag>
    std::uint16_t find_or_add_field_reference(std::uint16_t class_index, std::uint16_t name_and_type_index, NameAndTypeConstantCache& cache,
                                              Benaphore& lock);
};
}
