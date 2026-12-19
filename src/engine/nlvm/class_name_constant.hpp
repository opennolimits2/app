#pragma once

#include "engine/nlvm/nlvm_class_file.hpp"

#include <cstdint>
#include <map>

namespace engine::nlvm {
struct ClassNameConstant : ConstantInfo {
    std::uint16_t name_index = 0;

    ~ClassNameConstant() override;
};
}
