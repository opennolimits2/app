#pragma once

#include "engine/nlvm/nlvm_class_file.hpp"

#include <cstdint>
#include <map>

namespace engine::nlvm {
struct LongConstant : ConstantInfo {
    std::int64_t value = 0;

    ~LongConstant() override;
};
}
