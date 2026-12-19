#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

enum class AlphaType : std::uint8_t {
    opaque = 0,
    binary = 1,
    translucent = 2,
};

enum class ToneCurve : std::uint8_t {
    inverted,
    linear_inverted,
    gamma,
};

struct BitmapPaletteEntry {
    std::uint32_t color = 0;
    std::uint64_t value = 0;
};

struct BitmapPalette {
    std::vector<BitmapPaletteEntry> entries;

    std::size_t size() const;
    bool is_valid_index(std::uint32_t index) const;
    std::uint32_t color(std::uint32_t index) const;
    void resize(std::uint32_t count);
    void set_entry(std::uint32_t index, std::uint32_t color, std::uint64_t value);
};

struct Bitmap : RefObject {
    Bitmap();
    ~Bitmap() override;

    bool loaded_from_jpeg = false;
    std::unique_ptr<std::uint32_t[]> pixels;
    BitmapSize size;
    std::unique_ptr<BitmapPalette> palette;

    void clear();
    void set_size(BitmapSize const& new_size);
    void set_pixels(BitmapSize const& new_size, std::unique_ptr<std::uint32_t[]> new_pixels);
    void copy_pixels(std::uint32_t const* source, std::int32_t width, std::int32_t height);
    bool reduce_to_single_color();
    void flip_vertical();
    void flip_horizontal();
    void fill(std::uint32_t color);
    void set_alpha(std::int32_t alpha);
    void apply_tone_curve(float gamma, ToneCurve type, float scale, float offset);
    void fix_zero_alpha(bool alpha_tested, bool linear);
    AlphaType alpha_type() const;
    void copy_rectangle(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height, std::int32_t destination_x,
                        std::int32_t destination_y, std::int32_t destination_pitch, std::int32_t destination_height, std::uint32_t* destination) const;
    void set_saturation(float saturation);
    void resize(BitmapSize const& new_size, bool srgb, bool parallel);
    void resize_canvas(BitmapSize const& new_size, std::uint32_t color, std::int32_t offset_x, std::int32_t offset_y);
    void scale_into(BitmapSize const& new_size, bool srgb, bool parallel, std::uint32_t* destination) const;
    void blur(std::int32_t kernel_size, float const* kernel, std::int32_t pass_count);
    static void gaussian_kernel(std::int32_t size, float* kernel);
    void assign(Bitmap const& source);
    void convert_height_to_normals(float scale, bool sobel_filter, bool wrap_edges, bool height_in_alpha, std::int32_t parallel);

private:
    static std::uint32_t gray_with_alpha(std::uint32_t luminance, std::uint32_t color);
};

IntrusivePointer<Bitmap> create_bitmap();

}
