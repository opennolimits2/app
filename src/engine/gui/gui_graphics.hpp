#pragma once

#include "engine/base_object.hpp"
#include "engine/gui/aligned_pixels_deleter.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/row_span.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct Bitmap;
}

namespace engine::gui {
struct Font;
struct GUIObject;
struct Graphics;
struct RasterFont;

enum class LabelAlignment {
    start,
    end,
    fill,
};

enum class BlendMode {
    copy,
    copy_keeping_alpha,
    alpha_blend,
    additive,
    modulate,
    modulate_alpha_blend,
    inverted_modulate_alpha_blend,
};

enum class GradientCorner {
    top_left,
    top_right,
    bottom_right,
    bottom_left,
};

using PixelBlend = void (*)(std::uint32_t color, std::uint32_t* pixel);
using FactorPixelBlend = void (*)(std::uint32_t color, std::uint32_t* pixel, float factor);

struct GraphicsFunctions {
    PixelBlend copy_pixel = nullptr;
    PixelBlend alpha_blend_pixel = nullptr;
    PixelBlend add_pixel = nullptr;
    FactorPixelBlend copy_pixel_with_factor = nullptr;
    FactorPixelBlend alpha_blend_pixel_with_factor = nullptr;
    FactorPixelBlend add_pixel_with_factor = nullptr;
};

GraphicsFunctions const& graphics_functions();
std::uint8_t const* color_blend_table();

std::uint32_t blend_with_table(std::uint8_t const* table, std::uint32_t color, std::int32_t weight, std::uint32_t destination);
std::uint32_t blend_glyph_color(std::uint32_t color, std::uint32_t coverage, std::uint32_t destination);

struct Graphics : BaseObject {
    std::vector<Rect> clip_stack;
    std::vector<Point> translation_stack;
    Point origin;
    std::uint32_t color = 0;
    std::uint32_t gradient_top_left = 0;
    std::uint32_t gradient_bottom_left = 0;
    std::uint32_t gradient_top_right = 0;
    std::uint32_t gradient_bottom_right = 0;
    BlendMode blend_mode = BlendMode::copy;
    bool gradient_enabled = false;
    std::uint64_t tab_width = 0;
    std::wstring converted_text;
    Rect gradient_rect;
    float gradient_horizontal_scale = 0.0f;
    float gradient_vertical_scale = 0.0f;
    std::unique_ptr<std::uint32_t[], AlignedPixelsDeleter> pixels;
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t clip_left = 0;
    std::int32_t clip_top = 0;
    std::int32_t clip_right = 0;
    std::int32_t clip_bottom = 0;
    std::int32_t span_top = 0;
    std::int32_t span_bottom = 0;
    std::vector<RowSpan> row_spans;
    IntrusivePointer<Font> font;
    std::uint8_t alpha = 0;
    std::uint8_t effective_alpha = 0;
    std::uint8_t saturation = 0;
    float text_x = 0.0f;
    std::int32_t text_y = 0;
    std::int32_t line_start_x = 0;
    bool swaps_red_and_blue = false;
    bool traces_drawing = false;
    PixelBlend blend_pixel = nullptr;
    FactorPixelBlend blend_pixel_with_factor = nullptr;
    std::uint32_t (Graphics::*gradient)(std::int32_t x, std::int32_t y) const = nullptr;

    explicit Graphics(bool swaps_channels);
    ~Graphics() override;
    void reset();
    void reset_state();
    std::uint32_t* allocate_pixels(std::int32_t new_width, std::int32_t new_height);
    void release_pixels();
    Point translation() const;
    std::uint32_t adjusted_color(std::uint32_t requested) const;
    std::uint32_t gradient_color(std::int32_t x, std::int32_t y) const;

    void push_translation(Point const* offset);
    void pop_translation();
    void set_saturation(std::uint8_t new_saturation);
    void set_color(std::uint32_t requested);
    std::uint32_t current_color() const;
    BlendMode set_blend_mode(BlendMode mode);
    void set_gradient_color(std::int32_t corner, std::uint32_t requested);
    void set_gradient_rect(Rect const* rect);
    std::uint32_t horizontal_gradient_color(std::int32_t x, std::int32_t y) const;
    std::uint32_t vertical_gradient_color(std::int32_t x, std::int32_t y) const;
    std::uint32_t bilinear_gradient_color(std::int32_t x, std::int32_t y) const;
    void push_clip(Rect const* rect, bool expand);
    void pop_clip();
    void clip_rect(Rect* result) const;
    bool has_pushed_clip() const;
    void set_font(Font* new_font);
    void fill_rect(Rect const* rect);
    bool visible_part(Rect const* rect, Rect* result) const;
    void draw_free_line(std::int32_t first_x, std::int32_t first_y, std::int32_t second_x, std::int32_t second_y);
    void set_pixel(std::int32_t x, std::int32_t y);
    void draw_bitmap(std::int32_t x, std::int32_t y, Bitmap const* bitmap);
    void draw_bitmap_region(std::int32_t x, std::int32_t y, Bitmap const* bitmap, std::int32_t source_x, std::int32_t source_y,
                            std::int32_t region_width, std::int32_t region_height);
    void set_pixel_color(std::int32_t x, std::int32_t y, std::uint32_t requested);
    std::uint32_t pixel_at(std::int32_t x, std::int32_t y) const;
    void draw_line(std::int32_t first_x, std::int32_t first_y, std::int32_t second_x, std::int32_t second_y);
    void draw_thick_line(std::int32_t first_x, std::int32_t first_y, std::int32_t second_x, std::int32_t second_y, std::int32_t thickness);
    void draw_rect(Rect const* rect);
    void draw_thick_rect(Rect const* rect, std::int32_t thickness);
    void text_position(std::int32_t* x, std::int32_t* y) const;
    void draw_glyph(RasterFont* glyph_font, std::uint32_t character, float* pen_x, std::int32_t pen_y);
    void copy_to_bitmap(Bitmap* target, Rect const* area) const;
    void draw_bitmap_scaled(std::int32_t x, std::int32_t y, std::int32_t target_width, std::int32_t target_height, bool repeats_horizontally,
                            bool repeats_vertically, Bitmap const* bitmap, std::int32_t source_x, std::int32_t source_y, std::int32_t source_width,
                            std::int32_t source_height);
    void draw_wide_text(std::int32_t x, std::int32_t y, LabelAlignment horizontal_alignment, LabelAlignment vertical_alignment, wchar_t const* text,
                        std::size_t length);
    void print_text(std::int32_t x, std::int32_t y, LabelAlignment horizontal_alignment, LabelAlignment vertical_alignment, std::string const& text);
    void print_c_text(std::int32_t x, std::int32_t y, LabelAlignment horizontal_alignment, LabelAlignment vertical_alignment, char const* text);
    void text_out(GUIObject* object, std::int32_t x, std::int32_t y, char const* method);
    void draw_antialiased_line(float first_x, float first_y, float second_x, float second_y);
    void draw_antialiased_polyline(Vector2<float> const* points, std::size_t count, bool closed);
    void draw_circle(std::int32_t center_x, std::int32_t center_y, std::int32_t radius);
    void draw_rounded_rect(Rect const* rect, std::int32_t radius, std::int32_t thickness);
    void draw_rounded_outline(Rect const* rect, std::int32_t radius);
    void fill_rounded_rect(Rect const* rect, std::int32_t radius);
    void fill_polygon(Point const* points, std::int32_t count, bool inclusive);
    void add_polygon_edge(Point const* from, Point const* to, std::int32_t extension);
    void blend_antialiased_pixel(std::int32_t x, std::int32_t y, float factor);
    RowSpan& row_span(std::int64_t row);
    void fill_pixel(std::int32_t x, std::int32_t y);
    void fill_pixel_with_factor(std::int32_t x, std::int32_t y, float factor);
    bool is_visible_area(Point offset, std::int32_t left, std::int32_t top, std::int32_t right, std::int32_t bottom) const;
    std::uint32_t fill_color(std::int32_t x, std::int32_t y) const;
    bool is_visible_pixel(Point offset, std::int32_t x, std::int32_t y) const;
    void invert_pixel(std::int32_t x, std::int32_t y);
    void invert_frame(std::int32_t x, std::int32_t y, std::int32_t frame_width, std::int32_t frame_height);

    static std::uint32_t pixel_index(std::int32_t row, std::int32_t row_width, std::int32_t column) {
        return static_cast<std::uint32_t>(row) * static_cast<std::uint32_t>(row_width) + static_cast<std::uint32_t>(column);
    }
};

using GraphicsPointer = std::unique_ptr<Graphics>;

void copy_pixel(std::uint32_t color, std::uint32_t* pixel);
void alpha_blend_pixel(std::uint32_t color, std::uint32_t* pixel);
void add_pixel(std::uint32_t color, std::uint32_t* pixel);
void copy_pixel_with_factor(std::uint32_t color, std::uint32_t* pixel, float factor);
void alpha_blend_pixel_with_factor(std::uint32_t color, std::uint32_t* pixel, float factor);
void add_pixel_with_factor(std::uint32_t color, std::uint32_t* pixel, float factor);
}
