#pragma once

#include "engine/nlvm/nlvm_class_file.hpp"

namespace engine::nlvm {
struct DoubleConstant : ConstantInfo {
    double value = 0;

    ~DoubleConstant() override;
};
}
