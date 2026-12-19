#pragma once

#include "engine/htmlbrowser/h_block.hpp"

#include <cstdint>

namespace engine::htmlbrowser {
enum class VerticalAlignment {
    top,
    middle,
    bottom,
};

struct HTableCell : HBlock {
    ~HTableCell() override;
    void paint(gui::Graphics* graphics) override;
    std::int32_t natural_width() override;

    std::int32_t column = 0;
    std::int32_t row = 0;
    std::int32_t column_span = 0;
    std::int32_t row_span = 0;
    std::int32_t padding = 0;
    std::int32_t spacing = 0;
    std::int32_t fixed_width = 0;
    std::int32_t percent_width = 0;
    VerticalAlignment vertical_alignment = VerticalAlignment::top;
    bool width_is_percent = false;
    bool width_is_fixed = false;
    bool has_box = false;
};

inline HTableCell const* as_cell(HElement const* element) {
    return static_cast<HTableCell const*>(element);
}
}
