#pragma once

#include "engine/nlvm/nlvm_class_file.hpp"

#include <cstdint>
#include <map>

namespace engine::nlvm {
struct StringConstant : ConstantInfo {
    std::uint16_t utf8_index = 0;

    ~StringConstant() override;
};
}
