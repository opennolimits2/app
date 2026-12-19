#include "engine/gui/gui_types.hpp"

#include <algorithm>
#include <cstdint>

namespace engine::gui {

Rect Rect::united(Rect const& other) const {
    auto const left = std::min(other.x, x);
    auto const top = std::min(other.y, y);
    auto const right = std::max(width + x, other.width + other.x);
    auto const bottom = std::max(height + y, other.height + other.y);
    return {.x = left, .y = top, .width = right - left, .height = bottom - top};
}

bool Rect::intersects(Rect const& other) const {
    if (other.width + other.x <= x) {
        return false;
    }
    return other.x < width + x && other.y + other.height > y && other.y < y + height;
}

bool Rect::intersect(Rect const& other, Rect* result) const {
    auto const first_x = x;
    auto const second_x = other.x;
    auto const second_right = other.width + second_x;
    if (second_right <= first_x) {
        return false;
    }
    auto const first_y = y;
    auto const first_bottom = height + first_y;
    auto const second_y = other.y;
    auto const second_bottom = other.height + second_y;
    auto const first_right = width + first_x;
    if (!(second_x < first_right && second_bottom > first_y && second_y < first_bottom)) {
        return false;
    }
    auto const left = first_x > second_x ? first_x : second_x;
    auto const top = first_y > second_y ? first_y : second_y;
    result->x = left;
    result->y = top;
    result->width = (second_right < first_right ? second_right : first_right) - left;
    result->height = (second_bottom < first_bottom ? second_bottom : first_bottom) - top;
    return true;
}

bool Rect::is_inside(Rect const& outer) const {
    return x >= outer.x && width + x <= outer.width + outer.x && y >= outer.y && height + y <= outer.height + outer.y;
}

std::int32_t Rect::subtract(Rect const& removed, Rect* pieces) const {
    auto const rect_x = x;
    auto const rect_y = y;
    auto const rect_right = width + x;
    auto const rect_bottom = height + y;
    auto const removed_y = removed.y;
    auto const removed_right = removed.width + removed.x;
    auto const removed_bottom = removed.height + removed.y;
    std::int32_t count = 0;
    if (rect_y < removed_y) {
        pieces->x = rect_x;
        pieces->y = y;
        pieces->width = width;
        pieces->height = removed.y - y;
        pieces->height = std::min(pieces->height, height);
        count = pieces->width > 0 && pieces->height > 0 ? 1 : 0;
    }
    auto const top = std::max(y, removed.y);
    auto const bottom = std::min(rect_bottom, removed_bottom);
    auto const overlap_height = bottom - top;
    if (overlap_height > 0) {
        auto const left_end = std::min(removed.x, rect_right);
        auto const right_start = std::max(removed_right, x);
        if (left_end > x) {
            auto& piece = pieces[count];
            piece.x = x;
            piece.y = top;
            piece.width = left_end - x;
            piece.height = overlap_height;
            ++count;
        }
        if (rect_right - right_start > 0) {
            pieces[count] = {.x = right_start, .y = top, .width = rect_right - right_start, .height = overlap_height};
            ++count;
        }
    }
    if (rect_bottom > removed_bottom) {
        auto& piece = pieces[count];
        piece.x = x;
        piece.width = width;
        piece.y = std::max(y, removed_bottom);
        piece.height = rect_bottom - piece.y;
        if (piece.width > 0 && piece.height > 0) {
            ++count;
        }
    }
    return count;
}

bool Rect::merge_adjacent(Rect const& current) {
    if (current.y == y && current.height == height) {
        auto const current_right = current.width + current.x;
        if (x >= current.x && x <= current_right) {
            auto const other_right = width + x;
            if (other_right <= current_right) {
                return false;
            }
            width = other_right - current.x;
            x = current.x;
            return true;
        }
        if (current.x < x) {
            return false;
        }
        auto const other_right = width + x;
        if (current.x > other_right || current_right <= other_right) {
            return false;
        }
        width = current_right - x;
        return true;
    }
    if (current.x != x || current.width != width) {
        return false;
    }
    auto const current_bottom = current.height + current.y;
    if (y >= current.y && y <= current_bottom) {
        auto const other_bottom = height + y;
        if (other_bottom <= current_bottom) {
            return false;
        }
        height = other_bottom - current.y;
        y = current.y;
        return true;
    }
    if (current.y < y) {
        return false;
    }
    auto const other_bottom = height + y;
    if (current.y > other_bottom || current_bottom <= other_bottom) {
        return false;
    }
    height = current_bottom - y;
    return true;
}

}
