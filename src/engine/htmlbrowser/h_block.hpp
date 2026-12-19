#pragma once

#include "engine/htmlbrowser/h_element.hpp"

#include <cstdint>
#include <vector>

namespace engine::htmlbrowser {
struct HBlock : HElement {
    ~HBlock() override;
    std::int32_t natural_width() override;

    std::vector<IntrusivePointer<HElement>> children;
};
}
