#pragma once

#include "engine/nlvm/nlvm_class_file.hpp"

#include <cstdint>
#include <map>

namespace engine::nlvm {
struct InstanceFieldReferenceConstant : ConstantInfo {
    std::uint16_t class_index = 0;
    std::uint16_t name_and_type_index = 0;

    ~InstanceFieldReferenceConstant() override;
};
}
