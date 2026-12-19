#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/fourier.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/alphanizer_entry.hpp"
#include "nolimits/water.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
struct ObjectEventData;
}

namespace nolimits {
struct AlphanizerAlias {
    std::int32_t from = 0;
    std::int32_t to = 0;
};

struct AlphanizerChoices {
    std::vector<AlphanizerEntry> entries;
    std::vector<AlphanizerAlias> aliases;

    std::int32_t index_from_value(std::int32_t value) const;
    std::int32_t value_of_selection(std::int32_t selection) const;
    void add_choice(char const* name, std::int32_t value, bool is_default);
};

struct AlphanizerPoint {
    std::int32_t x = 0;
    std::int32_t y = 0;
};

struct AlphanizerLine {
    AlphanizerPoint first;
    AlphanizerPoint second;
    std::uint32_t color = 0;
};

enum class AlphanizeMode {
    similar_color = 0,
    fourier = 1,
    inverse_fourier = 2,
    gray_fill_for_transparent = 3,
    red_as_gray = 4,
    four_images = 5,
    ocean_spectrum = 6,
    gaussian_noise = 7,
    butterfly = 8,
    luminance_threshold = 9,
    dither_luminance = 10,
    reference_color_fill = 11,
    dither_alpha = 12,
    random_lines = 13,
    random_advanced_lines = 14,
    alpha_marker = 15,
    fix_alpha = 16,
    half_size = 17,
};

enum class AlphanizeOutput {
    preview = 0,
    combined = 1,
    color_map = 2,
    base_map = 3,
};

enum class AlphanizeDisplay {
    preview = 0,
    base_map = 1,
    color_map = 2,
};

struct AlphanizerDialog : engine::gui::Dialog {
    AlphanizerDialog();
    ~AlphanizerDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;

    AlphanizerChoices modes;
    AlphanizerChoices displays;
    float hue_factor = 0;
    float saturation_factor = 0;
    AlphanizeMode mode = AlphanizeMode::similar_color;
    AlphanizeDisplay display = AlphanizeDisplay::preview;
    engine::FilePath path;
    engine::IntrusivePointer<engine::Bitmap> original;
    std::uint32_t reference_color = 0;
    std::uint32_t preview_color = 0;

    void browse_original();
    void save_result(AlphanizeOutput type);
    void update_preview();
    engine::IntrusivePointer<engine::Bitmap> alphanize(AlphanizeOutput type, std::string* suffix);
    std::uint32_t alphanize_pixel(AlphanizeMode pixel_mode, std::uint32_t color, AlphanizeOutput type) const;
    void fill_combo_box(char const* identifier, AlphanizerChoices const& choices);

private:
    struct ChannelFractions {
        float red;
        float green;
        float blue;
    };

    static void draw_random_lines(std::uint64_t count, engine::Bitmap* bitmap, char const* timer_name, bool advanced);
    static std::int32_t minimum_one(std::int32_t value);
    static void draw_line(engine::Bitmap* bitmap, AlphanizerPoint first, AlphanizerPoint second, std::uint32_t color);
    static void draw_advanced_line(engine::Bitmap* bitmap, AlphanizerPoint first, AlphanizerPoint second, std::uint32_t color);
    static std::int32_t padded_size(std::int32_t size);
    static ChannelFractions channel_fractions(std::uint32_t color);
    static bool is_gray(std::uint32_t color);
    static void apply_error(float* target, float error, float weight);
    static std::uint32_t* pixel_at(engine::Bitmap* bitmap, std::int64_t row, std::int64_t column);
    static void dither_luminance(engine::Bitmap* source, engine::IntrusivePointer<engine::Bitmap>& dithered, std::int32_t width, std::int32_t height);
    static void dither_alpha(engine::Bitmap* source, engine::IntrusivePointer<engine::Bitmap>& dithered, std::int32_t width, std::int32_t height,
                             std::uint32_t reference_color);
    static void reset_with_new_bitmap(engine::IntrusivePointer<engine::Bitmap>& reference);
    static void bitmap_fourier(engine::Bitmap* source, engine::Bitmap* destination, bool round_trip);
};

}
