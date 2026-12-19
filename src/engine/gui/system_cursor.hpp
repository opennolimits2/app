#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct Bitmap;
}

namespace engine::gui {
struct BitmapLoader;

constexpr std::int32_t CURSOR_EXTENT = 32;
constexpr std::size_t cursor_row_bytes = 0x80;

enum class SystemCursorType {
    image,
    arrow,
    wait,
    horizontal_resize,
    vertical_resize,
    diagonal_down_resize,
    diagonal_up_resize,
    resize_all,
    pointing_hand,
    closed_hand,
    crosshair,
};

struct SystemCursor : RefObject {
    SystemCursorType shape = SystemCursorType::image;

    static std::vector<std::uint32_t> flipped_pixels(engine::Bitmap const* bitmap);
    static float scaled_hot_spot(std::int32_t hot_spot, std::int32_t extent);
    static IntrusivePointer<SystemCursor> for_type(SystemCursorType type);
    static void push_wait();
    static void pop_wait();

private:
    static void show(SystemCursor* cursor);
};
}
