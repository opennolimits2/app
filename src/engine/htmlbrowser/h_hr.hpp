#pragma once

#include "engine/htmlbrowser/h_span.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::htmlbrowser {
struct HHr : HSpan {
    void paint(gui::Graphics* graphics) override;
    std::int32_t natural_width() override;
};
}
