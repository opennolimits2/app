#include "engine/nlvm/constant_pool.hpp"

#include <cstdint>

namespace engine::nlvm {
std::uint16_t ConstantPool::find_or_add_special_method_reference(std::uint16_t class_index, std::uint16_t name_and_type_index) {
    return find_or_add_method_reference(class_index, name_and_type_index, true);
}

std::uint16_t ConstantPool::find_or_add_virtual_method_reference(std::uint16_t class_index, std::uint16_t name_and_type_index) {
    return find_or_add_method_reference(class_index, name_and_type_index, false);
}
}
