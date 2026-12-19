#pragma once

#include "engine/htmlbrowser/h_element.hpp"
#include "engine/htmlbrowser/h_table_part.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct Bitmap;
}

namespace engine::gui {
struct Graphics;
}

namespace engine::htmlbrowser {
struct HTable : HElement {
    ~HTable() override;
    void paint(gui::Graphics* graphics) override;
    std::int32_t natural_width() override;
    void column_widths(std::vector<std::int32_t>& result, std::int32_t available) const;
    std::int32_t spanning_width(std::int32_t column, std::int32_t available) const;

    std::int32_t border = 0;
    std::int32_t padding = 1;
    std::int32_t spacing = 2;
    IntrusivePointer<HTablePart> header;
    IntrusivePointer<HTablePart> footer;
    IntrusivePointer<HTablePart> body;
    IntrusivePointer<Bitmap> background;
    std::int32_t percent_width = 0;
    std::int32_t fixed_width = 0;
    bool width_is_percent = false;
    bool width_is_fixed = false;
    bool background_has_alpha = false;
    std::int32_t total_width(std::vector<std::int32_t> const& widths) const;
    HTablePart* create_table_part() const;
};
}
