#pragma once

#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::gui {
struct Point {
    std::int32_t x = 0;
    std::int32_t y = 0;
};

struct WheelMotion {
#if defined(__APPLE__)
    static constexpr float UNITS_PER_NOTCH = 40.0f;
#else
    static constexpr float UNITS_PER_NOTCH = 360.0f;
#endif

    Vector2<float> delta;
    bool flipped = false;

    Vector2<float> device_delta() const {
        return flipped ? Vector2<float>{.x = -delta.x, .y = -delta.y} : delta;
    }
};

struct GestureMotion {
    Point position;
    float delta = 0;
};

struct Size {
    std::int32_t width = 0;
    std::int32_t height = 0;

    bool operator==(Size const&) const = default;
};

struct Rect {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;

    bool operator==(Rect const&) const = default;

    bool contains(Point const& point) const {
        return x <= point.x && y <= point.y && width + x > point.x && height + y > point.y;
    }

    Size size() const {
        return {.width = width, .height = height};
    }

    Rect united(Rect const& other) const;
    bool intersects(Rect const& other) const;
    bool intersect(Rect const& other, Rect* result) const;
    bool is_inside(Rect const& outer) const;
    std::int32_t subtract(Rect const& removed, Rect* pieces) const;
    bool merge_adjacent(Rect const& current);
};

struct Insets {
    std::int32_t top = 0;
    std::int32_t left = 0;
    std::int32_t bottom = 0;
    std::int32_t right = 0;
};

enum class State {
    enabled,
    disabled,
    pressed,
    selected,
    focused,
    default_button,
    mouse_over,
    active,
    inactive,
    linear_blending,
    window_shadows,
};

struct Attachment {
    bool left = false;
    bool right = false;
    bool top = false;
    bool bottom = false;
    std::int32_t left_margin = 0;
    std::int32_t right_margin = 0;
    std::int32_t top_margin = 0;
    std::int32_t bottom_margin = 0;
};
}
