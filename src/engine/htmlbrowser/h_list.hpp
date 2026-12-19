#pragma once

#include "engine/htmlbrowser/h_block.hpp"

#include <cstdint>

namespace engine::htmlbrowser {
struct HList : HBlock {
    static constexpr float INDENT_SCALE = 26.0f;

    ~HList() override;
    std::int32_t natural_width() override;

    bool nested = false;
    bool ordered = false;
};
}
