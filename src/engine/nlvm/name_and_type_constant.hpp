#pragma once

#include "engine/nlvm/nlvm_class_file.hpp"

#include <cstdint>
#include <map>

namespace engine::nlvm {
struct NameAndTypeConstant : ConstantInfo {
    std::uint16_t name_index = 0;
    std::uint16_t descriptor_index = 0;

    ~NameAndTypeConstant() override;
};
}
