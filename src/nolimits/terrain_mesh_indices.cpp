#include "nolimits/terrain_mesh_indices.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {

namespace {

constexpr std::int32_t COORDINATE_MASK = 0xffff;
constexpr std::int32_t TRANSITION_LOOP_THRESHOLD = 6;

void push_triangle(TerrainIndexList& indices, std::int32_t first, std::int32_t second, std::int32_t third) {
    indices.push_back(first);
    indices.push_back(second);
    indices.push_back(third);
}

std::int32_t center_index(std::int32_t tile_size) {
    auto const half = tile_size / 2;
    return half * (tile_size + 2);
}

}

void append_tile_interior_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level) {
    auto const cells = tile_size >> level;
    auto const inner_cells = cells - 2;
    if (inner_cells == 0) {
        return;
    }
    auto const stride = tile_size + 1;
    if (cells == 1) {
        indices.reserve(indices.size() + 6);
        auto const last_row = stride * tile_size;
        auto const corner = last_row + tile_size;
        push_triangle(indices, tile_size, 0, corner);
        push_triangle(indices, corner, 0, last_row);
        return;
    }
    if (cells < 3) {
        return;
    }
    indices.reserve(indices.size() + static_cast<std::uint32_t>(6 * inner_cells * inner_cells));
    auto const step = tile_size / cells;
    for (std::int32_t row = 0; row != inner_cells; ++row) {
        auto const near_row = (row + 1) * step * stride;
        auto const far_row = (row + 2) * step * stride;
        for (std::int32_t column = 0; column != inner_cells; ++column) {
            auto const near_column = (column + 1) * step;
            auto const far_column = (column + 2) * step;
            if (((column + row) & 1) != 0) {
                push_triangle(indices, far_column + far_row, far_column + near_row, near_column + far_row);
                push_triangle(indices, near_column + far_row, far_column + near_row, near_column + near_row);
            } else {
                push_triangle(indices, far_column + near_row, near_column + near_row, far_column + far_row);
                push_triangle(indices, far_column + far_row, near_column + near_row, near_column + far_row);
            }
        }
    }
}

void append_first_edge_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level) {
    auto const cells = tile_size >> level;
    if (static_cast<std::uint32_t>(cells) < 2) {
        return;
    }
    indices.reserve(indices.size() + static_cast<std::uint32_t>(6 * cells));
    auto const stride = tile_size + 1;
    auto const last_cell = cells - 1;
    auto const row_step = stride << level;
    for (std::int32_t cell = 0; cell != cells; ++cell) {
        auto const low = cell << level;
        auto const high = (cell + 1) << level;
        auto const masked_high = high & COORDINATE_MASK;
        if ((cell & 1) != 0) {
            if (static_cast<std::uint32_t>(cell) >= static_cast<std::uint32_t>(last_cell)) {
                push_triangle(indices, (cell + stride) << level, masked_high, low);
            } else {
                push_triangle(indices, masked_high + row_step, masked_high, low + row_step);
                push_triangle(indices, (cell + stride) << level, masked_high, low);
            }
        } else {
            push_triangle(indices, masked_high, low, masked_high + row_step);
            if (cell != 0) {
                push_triangle(indices, masked_high + row_step, low, low + row_step);
            }
        }
    }
}

void append_first_edge_transition_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level) {
    auto const cells = tile_size >> level;
    if (cells == 1) {
        return;
    }
    if (cells == 2) {
        indices.push_back(tile_size);
        indices.push_back(0);
        indices.push_back(center_index(tile_size));
        return;
    }
    auto const two = 2 << level;
    auto const one = 1 << level;
    auto const row_step = (tile_size + 1) << level;
    auto const before_last = tile_size - two;
    auto const corner = (tile_size - one) + row_step;
    push_triangle(indices, tile_size, before_last, corner);
    push_triangle(indices, corner, before_last, before_last + row_step);
    if (cells >= TRANSITION_LOOP_THRESHOLD) {
        auto const last_group = static_cast<std::int32_t>(static_cast<std::uint32_t>(cells) >> 1) - 3;
        auto const column_base = row_step + one;
        for (std::int32_t group = 0;; ++group) {
            auto const base = (group + 1) * two;
            auto const next = base + two;
            auto const next_row = next + row_step;
            auto const middle = column_base + base;
            push_triangle(indices, next_row, next, middle);
            push_triangle(indices, middle, next, base);
            push_triangle(indices, middle, base, base + row_step);
            if (group == last_group) {
                break;
            }
        }
    }
    push_triangle(indices, 0, row_step + one, two);
    push_triangle(indices, two, row_step + one, row_step + two);
}

void append_second_edge_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level) {
    auto const cells = tile_size >> level;
    if (cells <= 1) {
        return;
    }
    indices.reserve(indices.size() + static_cast<std::size_t>(static_cast<std::int64_t>(6 * cells)));
    auto const step = tile_size / cells;
    auto const stride = tile_size + 1;
    auto const before_last_row = ((tile_size - step) & COORDINATE_MASK) * stride;
    auto const last_row = (tile_size & COORDINATE_MASK) * stride;
    for (std::int32_t cell = 0; cell != cells; ++cell) {
        auto const low = (cell * step) & COORDINATE_MASK;
        auto const high = ((cell + 1) * step) & COORDINATE_MASK;
        if ((cell & 1) != 0) {
            if (cell >= cells - 1) {
                push_triangle(indices, high + last_row, low + before_last_row, low + last_row);
            } else {
                push_triangle(indices, high + before_last_row, low + before_last_row, high + last_row);
                push_triangle(indices, high + last_row, low + before_last_row, low + last_row);
            }
        } else {
            push_triangle(indices, high + last_row, high + before_last_row, low + last_row);
            if (cell != 0) {
                push_triangle(indices, low + last_row, high + before_last_row, low + before_last_row);
            }
        }
    }
}

void append_second_edge_transition_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level) {
    auto const cells = tile_size >> level;
    if (cells == 1) {
        return;
    }
    auto const stride = tile_size + 1;
    auto const last_row = stride * tile_size;
    if (cells == 2) {
        indices.push_back(last_row + tile_size);
        indices.push_back(center_index(tile_size));
        indices.push_back(last_row);
        return;
    }
    auto const one = 1 << level;
    auto const column = (tile_size - one) * stride;
    auto const inner = column + (tile_size - one);
    auto const two = 2 << level;
    auto const before_last = tile_size - two;
    auto const corner = before_last + last_row;
    indices.push_back(last_row + tile_size);
    indices.push_back(inner);
    indices.push_back(corner);
    indices.push_back(corner);
    indices.push_back(inner);
    indices.push_back(column + before_last);
    if (cells >= TRANSITION_LOOP_THRESHOLD) {
        auto const last_group = static_cast<std::int32_t>(static_cast<std::uint32_t>(cells) >> 1) - 3;
        auto const column_base = column + one;
        for (std::int32_t group = 0;; ++group) {
            auto const base = (group + 1) * two;
            auto const near_column = base + column;
            auto const near_row = base + last_row;
            auto const middle = column_base + base;
            auto const next = base + two;
            auto const next_row = next + last_row;
            push_triangle(indices, near_column, near_row, middle);
            push_triangle(indices, middle, near_row, next_row);
            push_triangle(indices, middle, next_row, next + column);
            if (group == last_group) {
                break;
            }
        }
    }
    push_triangle(indices, column + two, column + one, last_row + two);
    push_triangle(indices, last_row + two, column + one, last_row);
}

void append_third_edge_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level) {
    auto const cells = tile_size >> level;
    if (cells <= 1) {
        return;
    }
    indices.reserve(indices.size() + static_cast<std::size_t>(static_cast<std::int64_t>(6 * cells)));
    auto const step = tile_size / cells;
    auto const stride = tile_size + 1;
    auto const last_column = tile_size & COORDINATE_MASK;
    auto const before_last_column = (tile_size - step) & COORDINATE_MASK;
    for (std::int32_t cell = 0; cell != cells; ++cell) {
        auto const low = cell * step;
        auto const high = (cell + 1) * step;
        if ((cell & 1) != 0) {
            auto const low_row = (low & COORDINATE_MASK) * stride;
            auto const high_row = (high & COORDINATE_MASK) * stride;
            push_triangle(indices, low_row + last_column, low_row + before_last_column, high_row + last_column);
            if (cell < cells - 1) {
                push_triangle(indices, high_row + last_column, low_row + before_last_column, high_row + before_last_column);
            }
        } else {
            auto const high_row = (high & COORDINATE_MASK) * stride;
            auto const low_row = (low & COORDINATE_MASK) * stride;
            push_triangle(indices, high_row + last_column, low_row + last_column, high_row + before_last_column);
            if (cell != 0) {
                push_triangle(indices, high_row + before_last_column, low_row + last_column, low_row + before_last_column);
            }
        }
    }
}

void append_third_edge_transition_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level) {
    auto const cells = tile_size >> level;
    if (cells == 1) {
        return;
    }
    if (cells == 2) {
        indices.push_back(tile_size);
        indices.push_back(center_index(tile_size));
        indices.push_back((tile_size + 2) * tile_size);
        return;
    }
    auto const stride = tile_size + 1;
    auto const one = 1 << level;
    auto const row_step = stride << level;
    auto const before_last = tile_size - one;
    auto const corner = before_last + row_step;
    auto const two = 2 << level;
    auto const top = two * stride;
    auto const top_last = top + tile_size;
    indices.push_back(tile_size);
    indices.push_back(corner);
    indices.push_back(top_last);
    indices.push_back(top_last);
    indices.push_back(corner);
    indices.push_back(top + before_last);
    if (cells >= TRANSITION_LOOP_THRESHOLD) {
        auto const last_group = static_cast<std::int32_t>(static_cast<std::uint32_t>(cells) >> 1) - 3;
        for (std::int32_t group = 0;; ++group) {
            auto const base = (group + 1) * two;
            auto const far_row = (base + two) * stride;
            auto const far_before_last = far_row + before_last;
            auto const far_last = far_row + tile_size;
            auto const middle = (base + one) * stride + before_last;
            auto const near_row = base * stride;
            auto const near_last = near_row + tile_size;
            push_triangle(indices, far_before_last, far_last, middle);
            push_triangle(indices, middle, far_last, near_last);
            push_triangle(indices, middle, near_last, near_row + before_last);
            if (group == last_group) {
                break;
            }
        }
    }
    auto const outer = tile_size + 2;
    auto const lower_row = (tile_size - two) * stride;
    auto const lower_last = lower_row + tile_size;
    auto const diagonal = before_last * outer;
    indices.push_back(outer * tile_size);
    indices.push_back(lower_last);
    indices.push_back(diagonal);
    indices.push_back(diagonal);
    indices.push_back(lower_last);
    indices.push_back(lower_row + before_last);
}

void append_fourth_edge_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level) {
    auto const cells = tile_size >> level;
    if (cells <= 1) {
        return;
    }
    auto const stride = tile_size + 1;
    auto const step = tile_size / cells;
    auto const step_offset = step & COORDINATE_MASK;
    for (std::int32_t cell = 0; cell != cells; ++cell) {
        auto const low = cell * step;
        auto const high = (cell + 1) * step;
        auto const high_row = (high & COORDINATE_MASK) * stride;
        auto const low_row = (low & COORDINATE_MASK) * stride;
        if ((cell & 1) != 0) {
            if (cell >= cells - 1) {
                push_triangle(indices, high_row, low_row + step_offset, low_row);
            } else {
                push_triangle(indices, high_row + step_offset, low_row + step_offset, high_row);
                push_triangle(indices, high_row, low_row + step_offset, low_row);
            }
        } else if (cell == 0) {
            push_triangle(indices, high_row + step_offset, low_row, high_row);
        } else {
            push_triangle(indices, low_row + step_offset, low_row, high_row + step_offset);
            push_triangle(indices, high_row + step_offset, low_row, high_row);
        }
    }
}

void append_fourth_edge_transition_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level) {
    auto const cells = tile_size >> level;
    if (cells == 1) {
        return;
    }
    auto const stride = tile_size + 1;
    if (cells == 2) {
        indices.push_back(stride * tile_size);
        indices.push_back(center_index(tile_size));
        indices.push_back(0);
        return;
    }
    auto const two = 2 << level;
    auto const top = two * stride;
    auto const outer = (tile_size + 2) << level;
    auto const one = 1 << level;
    indices.push_back(0);
    indices.push_back(top);
    indices.push_back(outer);
    indices.push_back(outer);
    indices.push_back(top);
    indices.push_back(top + one);
    if (cells >= TRANSITION_LOOP_THRESHOLD) {
        auto const last_group = static_cast<std::int32_t>(static_cast<std::uint32_t>(cells) >> 1) - 3;
        for (std::int32_t group = 0;; ++group) {
            auto const base = (group + 1) * two;
            auto const near_row = base * stride;
            auto const near_one = near_row + one;
            auto const middle = (base + one) * stride + one;
            auto const far_row = (base + two) * stride;
            push_triangle(indices, near_one, near_row, middle);
            push_triangle(indices, middle, near_row, far_row);
            push_triangle(indices, middle, far_row, far_row + one);
            if (group == last_group) {
                break;
            }
        }
    }
    auto const lower_row = (tile_size - two) * stride;
    auto const lower_one = lower_row + one;
    auto const diagonal = (tile_size - one) * stride + one;
    indices.push_back(lower_one);
    indices.push_back(lower_row);
    indices.push_back(diagonal);
    indices.push_back(diagonal);
    indices.push_back(lower_row);
    indices.push_back(stride * tile_size);
}

}
