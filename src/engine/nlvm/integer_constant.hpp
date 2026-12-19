#pragma once

#include "engine/nlvm/nlvm_class_file.hpp"

#include <cstdint>
#include <map>

namespace engine::nlvm {
struct IntegerConstant : ConstantInfo {
    std::int32_t value = 0;

    ~IntegerConstant() override;
};
}
