#pragma once

#include "engine/nlvm/nlvm_class_file.hpp"

namespace engine::nlvm {
struct FloatConstant : ConstantInfo {
    float value = 0;

    ~FloatConstant() override;
};
}
