#pragma once

#include "engine/htmlbrowser/h_block.hpp"
#include "engine/htmlbrowser/h_layouted_block.hpp"
#include "engine/htmlbrowser/h_table_cell.hpp"

#include <cstdint>
#include <vector>

namespace engine::htmlbrowser {
struct HBrowser;
struct HVisibleStyle;

struct HTablePart : HBlock {
    ~HTablePart() override;
    std::int32_t natural_width() override;
    void column_widths(std::vector<std::int32_t>& result) const;
    void layout(HBrowser* browser, HVisibleStyle* style, std::int32_t offset_x, std::int32_t offset_y, std::vector<std::int32_t> const& columns,
                std::vector<IntrusivePointer<HLayoutedBlock>>& cell_blocks, std::int32_t& total_height);

    std::int32_t padding = 0;
    std::int32_t spacing = 0;
    std::int32_t last_row = 0;

    std::int32_t normalized_extent();
};
}
