#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
struct Bitmap;
}

namespace engine::gui {
struct Graphics;

struct WindowShadow {
    IntrusivePointer<engine::Bitmap> bitmap;
    std::string skin_class_name;
    Insets insets;
    std::int32_t radius = 0;
    std::int32_t offset_x = 0;
    std::int32_t offset_y = 0;
    bool rendered = false;
    float falloff_scale = 0.0f;

    WindowShadow(char const* class_name, std::int32_t shadow_radius, std::int32_t shadow_offset_x, std::int32_t shadow_offset_y);
    WindowShadow(WindowShadow const&) = delete;
    WindowShadow& operator=(WindowShadow const&) = delete;
    std::uint32_t shadow_color(Graphics const* graphics, std::int32_t width, std::int32_t height, std::int32_t x, std::int32_t y) const;
    void render(Graphics const* graphics, std::int32_t width, std::int32_t height);
    void clear_frame(Graphics* graphics, std::int32_t width, std::int32_t height) const;
    void draw_frame(Graphics* graphics, std::int32_t width, std::int32_t height) const;

private:
    static void store(engine::Bitmap* target, std::int32_t column, std::int32_t row, std::uint32_t color);
};
}
