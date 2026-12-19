#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::gui {
struct View;
struct Window;

enum class CursorShape {
    none = -1,
    arrow,
    hand,
    resize_horizontal,
    resize_vertical,
    resize_northeast_southwest,
    resize_northwest_southeast,
    virtual_reality_dot,
};

struct WindowDrawItem {
    Window* window = nullptr;
    CursorShape cursor = CursorShape::none;
    Vector2<float> position;
    float depth = 0.0f;
};
}
