#include "nolimits/alphanizer_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/collada_timer.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_default_paths.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/hsb_color.hpp"
#include "engine/job_state.hpp"
#include "engine/lightwave/lightwave_scene.hpp"
#include "engine/pseudo_number_generator_mt19937.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/alphanizer_entry.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
#include "nolimits/channel_byte.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/fourier_512.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/profiling_timer.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {

using engine::Bitmap;
using engine::FilePath;
using engine::IntrusivePointer;
using engine::gui::ViewEvent;

constexpr char const* BROWSE_BITMAP_IDENTIFIER = "cbe0b155-fc72-4e35-9437-d6e881475a3b";

}

void AlphanizerDialog::fill_combo_box(char const* identifier, AlphanizerChoices const& choices) {
    auto const combo_box = find_combo_box_view(identifier);
    if (combo_box.get() == nullptr) {
        return;
    }
    combo_box->clear_items(false);
    for (auto const& entry : choices.entries) {
        combo_box->add_item(entry.name.c_str(), false);
    }
    combo_box->refresh_items();
}

AlphanizerDialog::AlphanizerDialog() : reference_color(0xff00ff00u), preview_color(0xff0000ffu) {
    hue_factor = 3.0f;
    saturation_factor = 0.0f;
    modes.add_choice("Alphanize by Similar Color", 0, true);
    displays.add_choice("Preview", 0, true);
    displays.add_choice("Base Map", 1, false);
    displays.add_choice("Color Map", 2, false);
    engine::FilePath const layout_path("base:data/gui/editor/develop/developalphanizer.xml");
    load_path(layout_path, true);
    fill_combo_box("mode.combobox", modes);
    fill_combo_box("display.combobox", displays);
    auto const view = find_image_view("original.image");
    if (view.get() != nullptr) {
        view->set_alpha_blending(false);
    }
}

AlphanizerDialog::~AlphanizerDialog() = default;

void AlphanizerDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->color("reference.color", &reference_color);
    exchange->color("preview.color", &preview_color);
    exchange->float_value("huefactor.textfield", &hue_factor);
    exchange->float_value("saturationfactor.textfield", &saturation_factor);
    std::int32_t mode_selection = modes.index_from_value(static_cast<std::int32_t>(mode));
    exchange->integer("mode.combobox", &mode_selection);
    mode = static_cast<AlphanizeMode>(modes.value_of_selection(mode_selection));
    std::int32_t display_selection = displays.index_from_value(static_cast<std::int32_t>(display));
    exchange->integer("display.combobox", &display_selection);
    display = static_cast<AlphanizeDisplay>(displays.value_of_selection(display_selection));
}

bool AlphanizerDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type > static_cast<std::uint8_t>(engine::gui::ViewEvent::foreground_color_changed)) {
        return false;
    }
    auto const type = static_cast<ViewEvent>(data->type);
    switch (type) {
    case ViewEvent::pressed: {
        if (source->has_identifier("browseoriginal.button")) {
            browse_original();
            return true;
        }
        if (source->has_identifier("savecombined.button")) {
            save_result(AlphanizeOutput::combined);
            return true;
        }
        if (source->has_identifier("savecolormap.button")) {
            save_result(AlphanizeOutput::color_map);
            return true;
        }
        if (source->has_identifier("savetexmap.button")) {
            save_result(AlphanizeOutput::base_map);
            return true;
        }
        return false;
    }
    case ViewEvent::mouse_down: {
        if (!source->has_identifier("original.image")) {
            return false;
        }
        ASSERT(std::holds_alternative<std::int32_t>(data->first) && std::holds_alternative<std::int32_t>(data->second));
        auto const x = std::get<std::int32_t>(data->first);
        auto const y = std::get<std::int32_t>(data->second);
        auto* const image_view = dynamic_cast<engine::gui::ImageView*>(source);
        if (image_view == nullptr) {
            return false;
        }
        auto const view_width = image_view->rect.width;
        auto const view_height = image_view->rect.height;
        if (view_width < 1 || view_height < 1) {
            return false;
        }
        if (original == nullptr) {
            return false;
        }
        auto const vertical_fraction = static_cast<float>(y) / static_cast<float>(view_height);
        auto const horizontal_fraction = static_cast<float>(x) / static_cast<float>(view_width);
        auto const horizontal_clamped = horizontal_fraction > 0.0f ? std::fmin(horizontal_fraction, 1.0f) : 0.0f;
        auto const bitmap_width = static_cast<std::int64_t>(original->size.width);
        auto const bitmap_height = original->size.height;
        auto const column_scaled = horizontal_clamped * static_cast<float>(bitmap_width);
        auto const column = static_cast<std::int32_t>(column_scaled);
        auto const vertical_limited = std::fmin(vertical_fraction, 1.0f);
        auto const flipped = 1.0f - vertical_limited;
        auto const vertical_flipped = vertical_fraction > 0.0f ? flipped : 1.0f;
        auto const row_scaled = vertical_flipped * static_cast<float>(bitmap_height);
        auto const row = static_cast<std::int32_t>(row_scaled);
        auto const last_column = static_cast<std::int32_t>(bitmap_width) - 1;
        auto const column_limited = column < last_column ? column : last_column;
        auto const column_clamped = column > 0 ? column_limited : 0;
        auto const last_row = bitmap_height - 1;
        auto const row_limited = row < last_row ? row : last_row;
        auto const row_clamped = row > 0 ? row_limited : 0;
        engine::PackedColor picked = {.channels = original->pixels[static_cast<std::int64_t>(row_clamped) * bitmap_width + column_clamped]};
        picked.set_alpha(0xff);
        reference_color = picked.channels;
        transfer_data(false, "reference.color");
        return false;
    }
    case ViewEvent::integer_value_changed: {
        if (!source->has_identifier("mode.combobox") && !source->has_identifier("display.combobox")) {
            return false;
        }
        update_preview();
        return true;
    }
    case ViewEvent::edit_committed: {
        if (!source->has_identifier("huefactor.textfield") && !source->has_identifier("saturationfactor.textfield") &&
            !source->has_identifier("brightnessfactor.textfield")) {
            return false;
        }
        transfer_data(true, "huefactor.textfield");
        transfer_data(true, "saturationfactor.textfield");
        transfer_data(true, "brightnessfactor.textfield");
        update_preview();
        return false;
    }
    case ViewEvent::foreground_color_changed: {
        if (source->has_identifier("preview.color")) {
            preview_color = static_cast<std::uint32_t>(data->argument);
        } else if (source->has_identifier("reference.color")) {
            reference_color = static_cast<std::uint32_t>(data->argument);
        } else {
            return false;
        }
        update_preview();
        return true;
    }
    default:
        return false;
    }
}

void AlphanizerDialog::browse_original() {
    engine::IntrusivePointer<engine::gui::BitmapPreviewLoader> const loader{new engine::gui::BitmapPreviewLoader(true)};
    ChosenFiles chosen;
    engine::JobState job;
    transfer_data(true, "mode.combobox");
    if (mode == AlphanizeMode::four_images) {
        auto const flags = engine::gui::FileDialogFlag::open | engine::gui::FileDialogFlag::multiple_selection;
        engine::gui::DialogResult result{};
        engine::gui::GuiDefaultPaths::instance().set_default_path_if_absent(BROWSE_BITMAP_IDENTIFIER, default_browser_directory());
        {
            FilePath const directory;
            result = choose_files(&flags, "Select 4 Images", nullptr, BROWSE_BITMAP_IDENTIFIER, &directory, bitmap_file_filter(false), &chosen.files,
                                  loader.get());
        }
        if (result != engine::gui::DialogResult::accepted || chosen.files.size() != 4) {
            return;
        }
        bool combined = false;
        {
            IntrusivePointer<Bitmap> first;
            IntrusivePointer<Bitmap> second;
            IntrusivePointer<Bitmap> third;
            IntrusivePointer<Bitmap> fourth;
            auto* const paths = chosen.files.data();
            first = engine::load_bitmap(job, paths[0]);
            if (first.get() != nullptr) {
                auto const width = first->size.width;
                auto const height = first->size.height;
                second = engine::load_bitmap(job, paths[1]);
                if (second.get() != nullptr && width == second->size.width && height == second->size.height) {
                    third = engine::load_bitmap(job, paths[2]);
                    if (third.get() != nullptr && width == third->size.width && height == third->size.height) {
                        fourth = engine::load_bitmap(job, paths[3]);
                        if (fourth.get() != nullptr && width == fourth->size.width && height == fourth->size.height && width >= 1 &&
                            height >= 1) {
                            original.reset();
                            original.reset(new Bitmap());
                            original->set_size({.width = width * 2, .height = height * 2});
                            auto const stride = [&] { return static_cast<std::int64_t>(original->size.width); };
                            for (std::int64_t row = 0; row != height; ++row) {
                                for (std::int64_t column = 0; column != width; ++column) {
                                    original->pixels[row * stride() + column] = first->pixels[row * first->size.width + column];
                                }
                            }
                            for (std::int64_t row = 0; row != height; ++row) {
                                for (std::int64_t column = 0; column != width; ++column) {
                                    original->pixels[row * stride() + width + column] = second->pixels[row * second->size.width + column];
                                }
                            }
                            for (std::int64_t row = 0; row != height; ++row) {
                                for (std::int64_t column = 0; column != width; ++column) {
                                    original->pixels[(height + row) * stride() + column] = third->pixels[row * third->size.width + column];
                                }
                            }
                            for (std::int64_t row = 0; row != height; ++row) {
                                for (std::int64_t column = 0; column != width; ++column) {
                                    original->pixels[(height + row) * stride() + width + column] = fourth->pixels[row * fourth->size.width + column];
                                }
                            }
                            combined = true;
                        }
                    }
                }
            }
        }
        if (!combined) {
            return;
        }
    } else {
        bool accepted = false;
        engine::gui::GuiDefaultPaths::instance().set_default_path_if_absent(BROWSE_BITMAP_IDENTIFIER, default_browser_directory());
        {
            FilePath const directory;
            engine::gui::FileDialogFlag const flags{};
            accepted = choose_existing_files("Select Image", nullptr, BROWSE_BITMAP_IDENTIFIER, &directory, bitmap_file_filter(false), &chosen.files,
                                             loader.get(), &flags);
        }
        if (!accepted || chosen.files.size() != 1) {
            return;
        }
        path.assign(chosen.files[0]);
        original.reset();
        original = engine::load_bitmap(job, chosen.files[0]);
    }
    if (original != nullptr) {
        auto const view = find_image_view("original.image");
        if (view.get() != nullptr) {
            auto const image = engine::gui::make_image_bitmap(original.get(), true);
            view->set_image(image.get());
        }
    }
    update_preview();
}

void AlphanizerDialog::update_preview() {
    transfer_data(true, "mode.combobox");
    transfer_data(true, "display.combobox");
    auto const view = find_image_view("preview.image");
    if (view.get() == nullptr) {
        return;
    }
    std::string suffix;
    auto const type = display == AlphanizeDisplay::base_map    ? AlphanizeOutput::base_map
                      : display == AlphanizeDisplay::color_map ? AlphanizeOutput::color_map
                                                               : AlphanizeOutput::preview;
    auto const result = alphanize(type, &suffix);
    if (result.get() != nullptr) {
        auto const image = engine::gui::make_image_bitmap(result.get(), false);
        view->set_image(image.get());
    }
}

void AlphanizerDialog::save_result(AlphanizeOutput type) {
    std::string suffix;
    auto const result = alphanize(type, &suffix);
    if (result.get() == nullptr) {
        return;
    }
    FilePath chosen_path;
    FilePath proposed_path;
    if (!path.text.empty()) {
        if (type == AlphanizeOutput::combined || type == AlphanizeOutput::color_map || type == AlphanizeOutput::base_map) {
            proposed_path.assign(path);
            if (type == AlphanizeOutput::color_map) {
                proposed_path.remove_extension();
                proposed_path.append("_colormap.png");
            } else if (suffix.empty()) {
                proposed_path.remove_extension();
                proposed_path.append(type == AlphanizeOutput::combined ? "_combinedmap.png" : "_basemap.png");
            } else {
                proposed_path.remove_extension();
                proposed_path.append(suffix.c_str());
                proposed_path.append(".png");
            }
        }
    }
    if (!choose_file("Save Texture File", ".png", "nolimits::NLAlphanizerDialog::onSaveResult", &proposed_path, "Portable network graphics file (*.png)|*.png||", &chosen_path, nullptr)) {
        return;
    }
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    auto const file = engine::open_normal_file(chosen_path);
    if (file->open_for_writing()) {
        auto saver = engine::create_png_bitmap_loader_and_saver(false);
        saver->save(file.get(), result.get(), engine::BitmapSaveLayout::rgba, 0xff);
        file->close();
    }
}

namespace {
using engine::BitmapSize;

using engine::PackedColor;

constexpr std::int32_t TIMER_START = 1;

constexpr std::int32_t SIZE_LIMIT = 0x40000000;

constexpr std::uint64_t RANDOM_LINE_COUNT = 10000;

constexpr std::int32_t NOISE_SIZE = 0x100;

constexpr std::int32_t OCEAN_SIZE = 0x100;

constexpr auto RIGHT_WEIGHT = 0.4375f;

constexpr auto BELOW_WEIGHT = 0.3125f;

constexpr auto BELOW_LEFT_WEIGHT = 0.1875f;

constexpr auto BELOW_RIGHT_WEIGHT = 0.0625f;

struct PixelResult {
    float red = 0;
    float green = 0;
    float blue = 0;
    float alpha = 0;
};
}

std::int32_t AlphanizerDialog::padded_size(std::int32_t size) {
    auto const limited = size < SIZE_LIMIT ? size : SIZE_LIMIT;
    if (limited == 0) {
        return 0;
    }
    if (limited < 0) {
        return size;
    }
    std::uint32_t power = 1;
    std::uint32_t current = 0;
    do {
        current = power;
        power = power << 1;
    } while (current < static_cast<std::uint32_t>(limited));
    return static_cast<std::int32_t>(current);
}

AlphanizerDialog::ChannelFractions AlphanizerDialog::channel_fractions(std::uint32_t color) {
    return {
        .red = static_cast<float>(color & 0xff) / MAXIMUM_CHANNEL,
        .green = static_cast<float>((color >> 8) & 0xff) / MAXIMUM_CHANNEL,
        .blue = static_cast<float>((color >> 16) & 0xff) / MAXIMUM_CHANNEL,
    };
}

bool AlphanizerDialog::is_gray(std::uint32_t color) {
    auto const red = color & 0xff;
    auto const green = (color >> 8) & 0xff;
    auto const blue = (color >> 16) & 0xff;
    auto const average = (red + green + blue) / 3;
    auto const red_distance = static_cast<std::uint32_t>(std::abs(static_cast<std::int32_t>(red - average)));
    auto const green_distance = static_cast<std::uint32_t>(std::abs(static_cast<std::int32_t>(green - average)));
    auto const blue_distance = static_cast<std::uint32_t>(std::abs(static_cast<std::int32_t>(blue - average)));
    auto gray = blue_distance < 3;
    if (green_distance > 2) {
        gray = false;
    }
    if (red_distance > 2) {
        gray = false;
    }
    return gray;
}

void AlphanizerDialog::apply_error(float* target, float error, float weight) {
    *target = error * weight + *target;
}

std::uint32_t* AlphanizerDialog::pixel_at(Bitmap* bitmap, std::int64_t row, std::int64_t column) {
    return &bitmap->pixels[row * static_cast<std::int64_t>(bitmap->size.width) + column];
}

void AlphanizerDialog::dither_luminance(Bitmap* source, IntrusivePointer<Bitmap>& dithered, std::int32_t width, std::int32_t height) {
    std::vector<float> values;
    auto const count = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width));
    if (count != 0) {
        values.assign(static_cast<std::size_t>(static_cast<std::int64_t>(count)), 0.0f);
    }
    dithered = engine::create_bitmap();
    dithered->set_size({.width = width, .height = height});
    if (height < 1 || width < 1) {
        return;
    }
    auto const columns = static_cast<std::uint64_t>(width);
    auto const rows = static_cast<std::uint64_t>(height);
    for (std::uint64_t row = 0; row != rows; ++row) {
        for (std::uint64_t column = 0; column != columns; ++column) {
            PackedColor const color{source->pixels[row * static_cast<std::uint64_t>(source->size.width) + column]};
            values.data()[row * columns + column] = color.luminance_fraction(engine::LuminanceMode::rec709_linear);
        }
    }
    auto quantize = [&](std::uint64_t row, std::uint64_t column) {
        auto* const value = &values.data()[row * columns + column];
        auto const current = *value;
        auto const quantized = current >= 0.5f ? 1.0f : 0.0f;
        *value = quantized;
        *pixel_at(dithered.get(), static_cast<std::int64_t>(row), static_cast<std::int64_t>(column)) = current < 0.5f || std::isnan(current) ? 0xff000000 : 0xffffffff;
        return current - quantized;
    };
    for (std::uint64_t row = 0; row != rows;) {
        auto const next_row = row + 1;
        if (next_row < rows) {
            auto const error = quantize(row, 0);
            auto* const current = values.data() + row * columns;
            auto* const below = values.data() + next_row * columns;
            if (width >= 2) {
                apply_error(&current[1], error, RIGHT_WEIGHT);
                apply_error(&below[0], error, BELOW_WEIGHT);
                apply_error(&below[1], error, BELOW_RIGHT_WEIGHT);
            } else {
                apply_error(&below[0], error, BELOW_WEIGHT);
            }
            if (width != 1) {
                for (std::uint64_t column = 0; column != columns - 1; ++column) {
                    auto const pixel_error = quantize(row, column + 1);
                    if (column + 2 < columns) {
                        apply_error(&current[column + 2], pixel_error, RIGHT_WEIGHT);
                    }
                    apply_error(&below[column], pixel_error, BELOW_LEFT_WEIGHT);
                    apply_error(&below[column + 1], pixel_error, BELOW_WEIGHT);
                    if (column + 2 < columns) {
                        apply_error(&below[column + 2], pixel_error, BELOW_RIGHT_WEIGHT);
                    }
                }
            }
        } else {
            for (std::uint64_t column = 0; column != columns; ++column) {
                auto const error = quantize(row, column);
                if (column + 1 < columns) {
                    apply_error(&values.data()[row * columns + column + 1], error, RIGHT_WEIGHT);
                }
            }
        }
        row = next_row;
    }
}

void AlphanizerDialog::dither_alpha(Bitmap* source, IntrusivePointer<Bitmap>& dithered, std::int32_t width, std::int32_t height, std::uint32_t reference_color) {
    std::vector<float> values;
    dithered->set_size({.width = width, .height = height});
    auto const count = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width));
    if (count != 0) {
        values.assign(static_cast<std::size_t>(static_cast<std::int64_t>(count)), 0.0f);
    }
    if (height < 1 || width < 1) {
        return;
    }
    auto const columns = static_cast<std::uint64_t>(width);
    auto const rows = static_cast<std::uint64_t>(height);
    for (std::uint64_t row = 0; row != rows; ++row) {
        for (std::uint64_t column = 0; column != columns; ++column) {
            auto const pixel = source->pixels[row * static_cast<std::uint64_t>(source->size.width) + column];
            *pixel_at(dithered.get(), static_cast<std::int64_t>(row), static_cast<std::int64_t>(column)) = pixel;
            values.data()[row * columns + column] = static_cast<float>(pixel >> 24);
        }
    }
    auto quantize = [&](std::uint64_t row, std::uint64_t column) {
        auto* const value = &values.data()[row * columns + column];
        auto* const pixel = pixel_at(dithered.get(), static_cast<std::int64_t>(row), static_cast<std::int64_t>(column));
        auto const current = *value;
        auto const alpha_byte = static_cast<std::uint8_t>(*pixel >> 24);
        auto const keeps_zero = !(current >= 128.0f) || alpha_byte == 0;
        auto const quantized = keeps_zero ? 0.0f : MAXIMUM_CHANNEL;
        *value = quantized;
        PackedColor quantized_pixel = {.channels = *pixel};
        quantized_pixel.set_alpha(quantized >= 128.0f ? 0xff : 0);
        *pixel = quantized_pixel.channels;
        return current - quantized;
    };
    for (std::uint64_t row = 0; row != rows; ++row) {
        auto const next_row = row + 1;
        if (next_row < rows) {
            auto const error = quantize(row, 0);
            auto* const current = values.data() + row * columns;
            auto* const below = values.data() + next_row * columns;
            if (width >= 2) {
                apply_error(&current[1], error, RIGHT_WEIGHT);
            }
            apply_error(&below[0], error, BELOW_WEIGHT);
            if (width >= 2) {
                apply_error(&below[1], error, BELOW_RIGHT_WEIGHT);
            }
            if (width == 1) {
                continue;
            }
            for (std::uint64_t column = 0; column != columns - 1; ++column) {
                auto const pixel_error = quantize(row, column + 1);
                if (column + 2 < columns) {
                    apply_error(&current[column + 2], pixel_error, RIGHT_WEIGHT);
                }
                apply_error(&below[column], pixel_error, BELOW_LEFT_WEIGHT);
                apply_error(&below[column + 1], pixel_error, BELOW_WEIGHT);
                if (column + 2 < columns) {
                    apply_error(&below[column + 2], pixel_error, BELOW_RIGHT_WEIGHT);
                }
            }
        } else {
            for (std::uint64_t column = 0; column != columns; ++column) {
                auto const error = quantize(row, column);
                if (column + 1 < columns) {
                    apply_error(&values.data()[row * columns + column + 1], error, RIGHT_WEIGHT);
                }
            }
        }
    }
    for (std::uint64_t row = 0; row != rows; ++row) {
        for (std::uint64_t column = 0; column != columns; ++column) {
            auto* const pixel = pixel_at(dithered.get(), static_cast<std::int64_t>(row), static_cast<std::int64_t>(column));
            if (static_cast<std::int32_t>(*pixel) >= 0) {
                *pixel = reference_color;
            }
            PackedColor opaque_pixel = {.channels = *pixel};
            opaque_pixel.set_alpha(0xff);
            *pixel = opaque_pixel.channels;
        }
    }
}

std::uint32_t AlphanizerDialog::alphanize_pixel(AlphanizeMode pixel_mode, std::uint32_t color, AlphanizeOutput type) const {
    float red = 0;
    float green = 0;
    float blue = 0;
    float alpha = 0;
    if (pixel_mode == AlphanizeMode::red_as_gray) {
        PackedColor gray{color};
        gray.set_red(static_cast<std::uint8_t>(color >> 24));
        gray.set_green(static_cast<std::uint8_t>(gray.channels >> 24));
        gray.set_blue(static_cast<std::uint8_t>(gray.channels >> 24));
        gray.set_alpha(0xff);
        auto const fractions = channel_fractions(gray.channels);
        red = fractions.red;
        green = fractions.green;
        blue = fractions.blue;
        alpha = static_cast<float>(gray.channels >> 24) / MAXIMUM_CHANNEL;
    } else if (pixel_mode == AlphanizeMode::gray_fill_for_transparent) {
        auto source = color;
        if ((color & 0xff000000u) == 0) {
            PackedColor gray{color};
            gray.set_red(0x7f);
            gray.set_green(0x7f);
            gray.set_blue(0x7f);
            source = gray.channels;
        }
        auto const fractions = channel_fractions(source);
        red = fractions.red;
        green = fractions.green;
        blue = fractions.blue;
        alpha = static_cast<float>(source >> 24) / MAXIMUM_CHANNEL;
    } else if (pixel_mode == AlphanizeMode::similar_color) {
        engine::HsbColor reference;
        engine::HsbColor pixel;
        PackedColor{.channels = reference_color}.hsb(&reference);
        PackedColor{.channels = color}.hsb(&pixel);
        auto const reference_is_gray = is_gray(reference_color);
        auto const pixel_is_gray = is_gray(color);
        auto const saturation_weight = std::fmax(saturation_factor, 0.0f);
        float hue_term = 0.0f;
        if (!(reference_is_gray && pixel_is_gray)) {
            hue_term = 2.0f;
            if (!(reference_is_gray || pixel_is_gray)) {
                auto const hue_weight = std::fmax(hue_factor, 0.0f);
                auto const reference_hue = engine::radians(reference.hue);
                auto const pixel_hue = engine::radians(pixel.hue);
                auto const difference = static_cast<float>(engine::radians_difference(static_cast<double>(reference_hue), static_cast<double>(pixel_hue)));
                auto const fraction = std::fabs(difference) / engine::radians(180.0f);
                auto const limited = std::fmin(fraction, 1.0f);
                auto const normalized = fraction > 0.0f ? limited : 0.0f;
                hue_term = hue_weight * normalized;
            }
        }
        auto const saturation_difference = std::fabs(reference.saturation - pixel.saturation);
        auto const saturation_term = saturation_weight * saturation_difference;
        auto const brightness_difference = std::fabs(reference.brightness - pixel.brightness);
        auto const brightness_term = brightness_difference * 0.0f;
        auto const partial = hue_term + saturation_term;
        auto const metric = partial + brightness_term;
        alpha = 1.0f;
        if (metric >= 1.0f) {
            auto const fractions = channel_fractions(color);
            red = fractions.red;
            green = fractions.green;
            blue = fractions.blue;
        } else {
            auto const inverse_brightness = 1.0f - reference.brightness;
            auto const limited_inverse = std::fmin(inverse_brightness, 1.0f);
            auto const darker_range = inverse_brightness > 0.0f ? limited_inverse : 0.0f;
            auto const limited_brightness = std::fmin(reference.brightness, 1.0f);
            auto const brighter_range = reference.brightness > 0.0f ? limited_brightness : 0.0f;
            auto const delta = pixel.brightness - reference.brightness;
            if (!(delta == 0.0f)) {
                auto const negated = -delta;
                auto const quotient = negated / brighter_range;
                auto const limited_quotient = std::fmin(quotient, 1.0f);
                auto const lower = quotient > 0.0f ? limited_quotient : 0.0f;
                auto const lower_alpha = brighter_range == 0.0f ? 1.0f : lower;
                auto const upper_quotient = delta / darker_range;
                auto const limited_upper = std::fmin(upper_quotient, 1.0f);
                auto const upper = upper_quotient > 0.0f ? limited_upper : 0.0f;
                auto const upper_alpha = darker_range == 0.0f ? 1.0f : upper;
                auto const darkens = !(delta > 0.0f);
                red = darkens ? 0.0f : 1.0f;
                alpha = darkens ? lower_alpha : upper_alpha;
                green = darkens ? 0.0f : 1.0f;
                blue = darkens ? 0.0f : 1.0f;
            } else {
                red = 0.5f;
                green = 0.5f;
                blue = 0.5f;
                alpha = 0.0f;
            }
        }
    }
    PixelResult result;
    result.red = red;
    result.green = green;
    result.blue = blue;
    result.alpha = alpha;
    if (type == AlphanizeOutput::base_map) {
        result.alpha = 1.0f;
    } else if (type == AlphanizeOutput::color_map) {
        auto const inverse = 1.0f - alpha;
        result.red = inverse;
        result.green = inverse;
        result.blue = inverse;
        result.alpha = 1.0f;
    } else if (type == AlphanizeOutput::preview) {
        auto const preview = channel_fractions(preview_color);
        auto const inverse = 1.0f - alpha;
        auto const scaled_red = red * alpha;
        result.red = preview.red * inverse + scaled_red;
        auto const scaled_green = green * alpha;
        auto const scaled_blue = blue * alpha;
        result.green = preview.green * inverse + scaled_green;
        result.blue = preview.blue * inverse + scaled_blue;
        result.alpha = 1.0f;
    }
    PackedColor packed;
    packed.set_red_fraction(result.red);
    packed.set_green_fraction(result.green);
    packed.set_blue_fraction(result.blue);
    packed.set_alpha_fraction(result.alpha);
    return packed.channels;
}

void AlphanizerDialog::reset_with_new_bitmap(IntrusivePointer<Bitmap>& reference) {
    reference.reset(new Bitmap());
}

void AlphanizerDialog::bitmap_fourier(Bitmap* source, Bitmap* destination, bool round_trip) {
    auto const width = source->size.width;
    ASSERT(destination->size.width == width);
    auto const height = source->size.height;
    ASSERT(destination->size.height == height);
    if (width < 1 || height < 1) {
        return;
    }
    engine::ColladaTimer const timer("Fourier", TIMER_START, engine::LogLevel::notice);
    auto const count = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width));
    std::vector<engine::FourierComplex> first(static_cast<std::size_t>(count));
    std::vector<engine::FourierComplex> second(static_cast<std::size_t>(count));
    for (std::int32_t row = 0; row != height; ++row) {
        for (std::int32_t column = 0; column != width; ++column) {
            auto const color = source->pixels[static_cast<std::int64_t>(row) * source->size.width + column];
            auto const red = static_cast<float>(color & 0xff) / MAXIMUM_CHANNEL;
            auto const green = static_cast<float>((color >> 8) & 0xff) / MAXIMUM_CHANNEL;
            auto const blue = static_cast<float>((color >> 16) & 0xff) / MAXIMUM_CHANNEL;
            auto const red_and_green = red + green;
            auto const total = blue + red_and_green;
            auto const gray = total / 3.0f;
            auto const limited = std::fmin(gray, 1.0f);
            first[static_cast<std::int64_t>(row) * width + column] = {.real = gray > 0.0f ? limited : 0.0f, .imaginary = 0.0f};
        }
    }
    forward_fourier_transform(first.data(), second.data(), width, height);
    if (round_trip) {
        inverse_fourier_transform(second.data(), first.data(), width, height);
        for (std::int32_t row = 0; row != height; ++row) {
            for (std::int32_t column = 0; column != width; ++column) {
                auto const value = first[static_cast<std::int64_t>(row) * width + column].real;
                PackedColor color;
                color.set_red_fraction(value);
                color.set_green_fraction(value);
                color.set_blue_fraction(value);
                color.set_alpha(0xff);
                destination->pixels[static_cast<std::int64_t>(row) * destination->size.width + column] = color.channels;
            }
        }
        return;
    }
    float largest = 0.0f;
    for (std::int64_t index = 0; index != count; ++index) {
        auto const real = second[index].real;
        auto const imaginary = second[index].imaginary;
        auto const squared_imaginary = imaginary * imaginary;
        auto const magnitude = std::sqrt(real * real + squared_imaginary);
        largest = magnitude > largest ? magnitude : largest;
    }
    if (largest > 0.0f) {
        for (std::int64_t index = 0; index != count; ++index) {
            second[index].real = second[index].real / largest;
            second[index].imaginary = second[index].imaginary / largest;
        }
    }
    auto const half_height = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) >> 1);
    auto const half_width = static_cast<std::int32_t>(static_cast<std::uint32_t>(width) >> 1);
    for (std::int32_t row = 0; row != height; ++row) {
        auto const shifted_row = (half_height + row) % height;
        for (std::int32_t column = 0; column != width; ++column) {
            auto const real = second[static_cast<std::int64_t>(row) * width + column].real;
            auto const imaginary = second[static_cast<std::int64_t>(row) * width + column].imaginary;
            auto const squared_imaginary = imaginary * imaginary;
            auto const magnitude = std::sqrt(real * real + squared_imaginary);
            auto const value = std::pow(magnitude, 0.3f);
            PackedColor color;
            color.set_red_fraction(value);
            color.set_green_fraction(value);
            color.set_blue_fraction(value);
            color.set_alpha(0xff);
            auto const shifted_column = (half_width + column) % width;
            destination->pixels[static_cast<std::int64_t>(destination->size.width) * shifted_row + shifted_column] = color.channels;
        }
    }
}

IntrusivePointer<Bitmap> AlphanizerDialog::alphanize(AlphanizeOutput type, std::string* suffix) {
    IntrusivePointer<Bitmap> result;
    auto const selected = mode;
    if (selected >= AlphanizeMode::fourier && selected <= AlphanizeMode::half_size && selected != AlphanizeMode::gray_fill_for_transparent &&
        selected != AlphanizeMode::red_as_gray) {
        if (original == nullptr) {
            return result;
        }
        auto const width = original->size.width;
        auto const height = original->size.height;
        switch (selected) {
        case AlphanizeMode::fourier:
        case AlphanizeMode::inverse_fourier: {
            result = engine::create_bitmap();
            BitmapSize size;
            size.width = padded_size(width);
            size.height = padded_size(height);
            original->resize(size, false, true);
            result->set_size(size);
            bitmap_fourier(original.get(), result.get(), selected == AlphanizeMode::inverse_fourier);
            return result;
        }
        case AlphanizeMode::four_images: {
            result = engine::create_bitmap();
            result->set_size({.width = width, .height = height});
            auto const quarter_height = height / 4;
            auto const new_half_width = engine::half_toward_zero(width);
            auto const new_half_height = engine::half_toward_zero(height);
            if (!(width >= 2 && height >= 4)) {
                return result;
            }
            IntrusivePointer<Bitmap> halved;
            IntrusivePointer<Bitmap> blended;
            reset_with_new_bitmap(halved);
            halved->set_size({.width = new_half_width, .height = new_half_height});
            std::array<float, 4> const quarter_weights = {0.25f, 0.25f, 0.25f, 0.25f};
            for (std::int64_t row = 0; row != new_half_height; ++row) {
                for (std::int64_t column = 0; column != new_half_width; ++column) {
                    std::array<PackedColor, 4> samples;
                    auto const stride = static_cast<std::int64_t>(original->size.width);
                    samples[0].channels = original->pixels[column + row * stride];
                    samples[1].channels = original->pixels[new_half_width + column + row * stride];
                    samples[2].channels = original->pixels[column + (new_half_height + row) * stride];
                    samples[3].channels = original->pixels[new_half_width + column + (new_half_height + row) * stride];
                    *pixel_at(halved.get(), row, column) = engine::mix_linear_colors(4, quarter_weights.data(), samples.data());
                }
            }
            reset_with_new_bitmap(blended);
            blended->set_size({.width = new_half_width, .height = new_half_height});
            auto const weight_denominator = static_cast<float>(quarter_height);
            for (std::int64_t row = 0; row != new_half_height; ++row) {
                for (std::int64_t column = 0; column != new_half_width; ++column) {
                    auto const shifted_row = (quarter_height + static_cast<std::int32_t>(row)) % new_half_height;
                    auto const offset = static_cast<float>(static_cast<std::int32_t>(row) - quarter_height);
                    auto const centered = offset + 0.5f;
                    auto const normalized = std::fabs(centered) / weight_denominator;
                    auto const inverse = 1.0f - normalized;
                    auto const limited = std::fmin(inverse, 1.0f);
                    auto const first_weight = inverse > 0.0f ? limited : 0.0f;
                    auto const second_weight = 1.0f - first_weight;
                    std::array<PackedColor, 2> samples;
                    samples[0].channels = *pixel_at(halved.get(), row, column);
                    samples[1].channels = *pixel_at(halved.get(), shifted_row, column);
                    std::array<float, 2> const weights = {first_weight, second_weight};
                    *pixel_at(blended.get(), row, column) = engine::mix_linear_colors(2, weights.data(), samples.data());
                }
            }
            for (std::int64_t row = 0; row != height; ++row) {
                for (std::int64_t column = 0; column != width; ++column) {
                    auto const shifted_row = static_cast<std::int32_t>(row) % new_half_height;
                    auto const offset = static_cast<float>(shifted_row - quarter_height);
                    auto const centered = offset + 0.5f;
                    auto const normalized = std::fabs(centered) / weight_denominator;
                    auto const inverse = 1.0f - normalized;
                    auto const limited = std::fmin(inverse, 1.0f);
                    auto const first_weight = inverse > 0.0f ? limited : 0.0f;
                    auto const second_weight = 1.0f - first_weight;
                    std::array<PackedColor, 2> samples;
                    samples[0].channels = original->pixels[row * static_cast<std::int64_t>(original->size.width) + column];
                    auto const shifted_column = static_cast<std::int32_t>(column) % new_half_width;
                    samples[1].channels = *pixel_at(blended.get(), shifted_row, shifted_column);
                    std::array<float, 2> const weights = {first_weight, second_weight};
                    *pixel_at(result.get(), row, column) = engine::mix_linear_colors(2, weights.data(), samples.data());
                }
            }
            return result;
        }
        case AlphanizeMode::ocean_spectrum: {
            engine::Vector2<float> const wind = {.x = 1.0f, .y = 1.0f};
            result = create_ocean_spectrum_bitmap(OCEAN_SIZE, &wind, 1000.0f, 4.0f, 40.0f);
            return result;
        }
        case AlphanizeMode::gaussian_noise: {
            engine::PseudoNumberGeneratorMT19937 generator(0x1571);
            result = engine::create_bitmap();
            result->set_size({.width = NOISE_SIZE, .height = NOISE_SIZE});
            for (std::int64_t row = 0; row != NOISE_SIZE; ++row) {
                for (std::int64_t column = 0; column != NOISE_SIZE; ++column) {
                    auto const pair = next_gaussian_pair(&generator);
                    auto const red_scaled = pair.first * 0.5f;
                    auto const red_fraction = red_scaled + 0.5f;
                    auto const red = byte_from_fraction(red_fraction);
                    auto const green_scaled = pair.second * 0.5f;
                    auto const green_fraction = green_scaled + 0.5f;
                    auto const green = byte_from_fraction(green_fraction);
                    *pixel_at(result.get(), row, column) = 0xff000000 | (static_cast<std::uint32_t>(green) << 8) | red;
                }
            }
            return result;
        }
        case AlphanizeMode::butterfly: {
            engine::ColladaTimer const timer("butterfly", TIMER_START, engine::LogLevel::notice);
            result = create_butterfly_bitmap(NOISE_SIZE);
            return result;
        }
        case AlphanizeMode::luminance_threshold: {
            result = engine::create_bitmap();
            result->set_size({.width = width, .height = height});
            if (height < 1 || width < 1) {
                return result;
            }
            for (std::int64_t row = 0; row != height; ++row) {
                for (std::int64_t column = 0; column != width; ++column) {
                    auto const color = *pixel_at(original.get(), row, column);
                    auto const luminance = PackedColor{color}.luminance(engine::LuminanceMode::rec709_linear);
                    auto const gray = static_cast<std::uint32_t>((static_cast<std::int32_t>(static_cast<std::int8_t>(luminance)) >> 7) & 0xff);
                    *pixel_at(result.get(), row, column) = gray * 0x10101 | 0xff000000;
                }
            }
            return result;
        }
        case AlphanizeMode::dither_luminance: {
            dither_luminance(original.get(), result, width, height);
            return result;
        }
        case AlphanizeMode::reference_color_fill: {
            result = engine::create_bitmap();
            result->set_size({.width = width, .height = height});
            if (height < 1 || width < 1) {
                return result;
            }
            for (std::int64_t row = 0; row != height; ++row) {
                for (std::int64_t column = 0; column != width; ++column) {
                    PackedColor color{*pixel_at(original.get(), row, column)};
                    if (static_cast<std::int32_t>(color.channels) >= 0) {
                        color.channels = reference_color;
                    }
                    color.set_alpha(0xff);
                    *pixel_at(result.get(), row, column) = color.channels;
                }
            }
            return result;
        }
        case AlphanizeMode::dither_alpha: {
            result = engine::create_bitmap();
            dither_alpha(original.get(), result, width, height, reference_color);
            return result;
        }
        case AlphanizeMode::random_lines:
        case AlphanizeMode::random_advanced_lines: {
            result = engine::create_bitmap();
            result->set_size(original->size);
            result->fill(0xff000000);
            if (selected == AlphanizeMode::random_lines) {
                draw_random_lines(RANDOM_LINE_COUNT, result.get(), "bresenham", false);
            } else {
                draw_random_lines(RANDOM_LINE_COUNT, result.get(), "bresenham advanced", true);
            }
            return result;
        }
        case AlphanizeMode::alpha_marker: {
            result = engine::create_bitmap();
            result->set_size(original->size);
            auto const total = static_cast<std::int64_t>(original->size.width) * original->size.height;
            for (std::int64_t index = 0; index != total; ++index) {
                PackedColor color{original->pixels[index]};
                auto const alpha = color.channels >> 24;
                if (alpha == 0xff) {
                    result->pixels[index] = color.channels;
                    continue;
                }
                if (alpha == 0) {
                    result->pixels[index] = 0xffff7f7f;
                    continue;
                }
                color.set_alpha(0xff);
                result->pixels[index] = color.channels;
            }
            return result;
        }
        case AlphanizeMode::fix_alpha: {
            suffix->assign("_fixed");
            result = engine::create_bitmap();
            result->assign(*original);
            auto const total = static_cast<std::int64_t>(result->size.width) * result->size.height;
            for (std::int64_t index = 0; index != total; ++index) {
                PackedColor color{result->pixels[index]};
                if ((color.channels >> 24) > 0xfe) {
                    continue;
                }
                color.set_alpha(0xff);
                result->pixels[index] = color.channels;
            }
            return result;
        }
        default: {
            result = engine::create_bitmap();
            auto const half_wide = engine::half_toward_zero(width);
            auto const half_tall = engine::half_toward_zero(height);
            auto const new_width = half_wide > 1 ? half_wide : 1;
            auto const new_height = half_tall > 1 ? half_tall : 1;
            suffix->assign("_halfsize");
            if (new_width == 0x400 && new_height == 0x400) {
                suffix->assign("_1K");
            } else if (new_width == 0x800 && new_height == 0x800) {
                suffix->assign("_2K");
            } else if (new_width == 0x1000 && new_height == 0x1000) {
                suffix->assign("_4K");
            }
            BitmapSize const size = {.width = new_width, .height = new_height};
            result->set_size(size);
            original->scale_into(size, true, true, result->pixels.get());
            return result;
        }
        }
    }
    if (original == nullptr) {
        return result;
    }
    auto const width = original->size.width;
    auto const height = original->size.height;
    result = engine::create_bitmap();
    result->set_size({.width = width, .height = height});
    if (height < 1) {
        return result;
    }
    for (std::int64_t row = 0; row != height; ++row) {
        if (width < 1) {
            continue;
        }
        for (std::int64_t column = 0; column != width; ++column) {
            auto const color = original->pixels[row * static_cast<std::int64_t>(original->size.width) + column];
            auto const converted = alphanize_pixel(mode, color, type);
            result->pixels[row * static_cast<std::int64_t>(result->size.width) + column] = converted;
        }
    }
    return result;
}

namespace {
constexpr std::int32_t ADVANCED_LENGTH_LIMIT = 0xc7;

void store_pixel(engine::Bitmap* bitmap, std::int64_t index, std::uint32_t color) {
    bitmap->pixels[index] = color;
}
}

std::int32_t AlphanizerDialog::minimum_one(std::int32_t value) {
    return static_cast<std::uint32_t>(value) > 1u ? value : 1;
}

void AlphanizerDialog::draw_random_lines(std::uint64_t count, engine::Bitmap* bitmap, char const* timer_name, bool advanced) {
    std::vector<AlphanizerLine> lines;
    engine::PseudoNumberGeneratorMT19937 generator(0x1571u);
    if (count != 0) {
        auto const width = bitmap->size.width;
        auto const height = bitmap->size.height;
        lines.resize(count);
        auto* generated = lines.data();
        for (auto remaining = count; remaining != 0; --remaining, ++generated) {
            generated->first.x = static_cast<std::int32_t>(generator.next() % static_cast<std::uint32_t>(width));
            generated->first.y = static_cast<std::int32_t>(generator.next() % static_cast<std::uint32_t>(height));
            generated->second.x = static_cast<std::int32_t>(generator.next() % static_cast<std::uint32_t>(width));
            generated->second.y = static_cast<std::int32_t>(generator.next() % static_cast<std::uint32_t>(height));
            engine::PackedColor color = {.channels = generated->color};
            color.set_red(static_cast<std::uint8_t>(generator.next() & 0xff));
            color.set_green(static_cast<std::uint8_t>(generator.next() & 0xff));
            color.set_blue(static_cast<std::uint8_t>(generator.next() & 0xff));
            color.set_alpha(static_cast<std::uint8_t>(0xffu));
            generated->color = color.channels;
        }
    }
    ProfilingTimer const timer(timer_name, 1);
    for (auto* line = lines.data(); line != lines.data() + lines.size(); ++line) {
        auto const first = line->first;
        auto const second = line->second;
        if (second.x == first.x) {
            if (second.y == first.y) {
                continue;
            }
            auto const difference = second.y - first.y;
            auto const start_y = difference < 0 ? second.y : first.y;
            auto const pitch = static_cast<std::int64_t>(bitmap->size.width);
            auto index = static_cast<std::int64_t>(start_y) * pitch + first.x;
            for (auto remaining = minimum_one(std::abs(difference)); remaining != 0; --remaining) {
                store_pixel(bitmap, index, line->color);
                index += pitch;
            }
            continue;
        }
        if (second.y == first.y) {
            auto const difference = second.x - first.x;
            auto const start_x = difference < 0 ? second.x : first.x;
            auto const pitch = static_cast<std::int64_t>(bitmap->size.width);
            auto index = pitch * first.y + start_x;
            for (auto remaining = minimum_one(std::abs(difference)); remaining != 0; --remaining) {
                store_pixel(bitmap, index, line->color);
                ++index;
            }
            continue;
        }
        if (!advanced) {
            draw_line(bitmap, first, second, line->color);
            continue;
        }
        auto const horizontal_length = std::abs(first.x - second.x);
        auto const vertical_length = std::abs(first.y - second.y);
        auto const longest = static_cast<std::uint32_t>(horizontal_length) > static_cast<std::uint32_t>(vertical_length) ? horizontal_length : vertical_length;
        if (static_cast<std::uint32_t>(longest) > static_cast<std::uint32_t>(ADVANCED_LENGTH_LIMIT)) {
            draw_advanced_line(bitmap, first, second, line->color);
        } else {
            draw_line(bitmap, first, second, line->color);
        }
    }
}

void AlphanizerDialog::draw_line(engine::Bitmap* bitmap, AlphanizerPoint first, AlphanizerPoint second, std::uint32_t color) {
    auto const delta_x = second.x - first.x;
    auto const absolute_x = std::abs(delta_x);
    auto const step_x = delta_x >= 0 ? (delta_x != 0 ? 1 : 0) : -1;
    auto const delta_y = second.y - first.y;
    auto const absolute_y = std::abs(delta_y);
    auto const step_y = delta_y >= 0 ? (delta_y != 0 ? 1 : 0) : -1;
    auto const pitch = static_cast<std::int64_t>(bitmap->size.width);
    if (static_cast<std::uint32_t>(absolute_y) > static_cast<std::uint32_t>(absolute_x)) {
        auto const double_x = absolute_x * 2;
        auto const double_y = absolute_y * 2;
        auto error = double_x - absolute_y;
        auto x = first.x;
        auto y = static_cast<std::int64_t>(first.y);
        for (std::int32_t index = 0;;) {
            store_pixel(bitmap, y * pitch + x, color);
            if (error >= 0) {
                do {
                    x += step_x;
                    error -= double_y;
                } while (error >= 0);
            }
            y += step_y;
            error += double_x;
            ++index;
            if (index == absolute_y) {
                return;
            }
        }
    }
    if (second.x == first.x) {
        return;
    }
    auto const double_y = absolute_y * 2;
    auto error = double_y - absolute_x;
    auto const double_x = absolute_x * 2;
    auto x = static_cast<std::int64_t>(first.x);
    auto y = first.y;
    auto const count = minimum_one(absolute_x);
    for (std::int32_t index = 0;;) {
        store_pixel(bitmap, pitch * y + x, color);
        if (error >= 0) {
            do {
                y += step_y;
                error -= double_x;
            } while (error >= 0);
        }
        x += step_x;
        error += double_y;
        ++index;
        if (index == count) {
            return;
        }
    }
}

void AlphanizerDialog::draw_advanced_line(engine::Bitmap* bitmap, AlphanizerPoint first, AlphanizerPoint second, std::uint32_t color) {
    auto const ordered = first.y <= second.y;
    auto const start_x = ordered ? first.x : second.x;
    auto const end_x = ordered ? second.x : first.x;
    auto const end_y = ordered ? second.y : first.y;
    auto const start_y = ordered ? first.y : second.y;
    auto const delta_x = end_x - start_x;
    auto const absolute_x = std::abs(delta_x);
    auto const step_x = delta_x >= 0 ? 1 : -1;
    auto const delta_y = end_y - start_y;
    auto const pitch = static_cast<std::int64_t>(bitmap->size.width);
    auto index = pitch * start_y + start_x;
    if (delta_x == 0) {
        if (delta_y < 0) {
            return;
        }
        for (auto count = delta_y + 1; count != 0; --count) {
            store_pixel(bitmap, index, color);
            index += pitch;
        }
        return;
    }
    if (end_y == start_y) {
        for (auto count = absolute_x + 1; count != 0; --count) {
            store_pixel(bitmap, index, color);
            index += step_x;
        }
        return;
    }
    if (absolute_x == delta_y) {
        auto const step = pitch + step_x;
        for (auto count = absolute_x + 1; count != 0; --count) {
            store_pixel(bitmap, index, color);
            index += step;
        }
        return;
    }
    if (absolute_x < delta_y) {
        auto const quotient = delta_y / absolute_x;
        auto const remainder = delta_y - quotient * absolute_x;
        auto const double_x = absolute_x << 1;
        auto const half = engine::half_toward_zero(quotient);
        auto first_run = half + (((remainder != 0 ? 1 : 0) | quotient) & 1);
        if (first_run >= 1) {
            do {
                store_pixel(bitmap, index, color);
                index += pitch;
            } while (--first_run != 0);
        }
        auto error = remainder - double_x;
        auto const step = static_cast<std::int64_t>(step_x);
        auto position = index + step;
        if (static_cast<std::uint32_t>(absolute_x) >= 2u) {
            std::int32_t counter = 0;
            auto const odd_bonus = -(quotient & 1) & absolute_x;
            error += odd_bonus;
            auto const double_remainder = remainder << 1;
            auto const limit = (absolute_x > 2 ? absolute_x : 2) - 2;
            for (;;) {
                error += double_remainder;
                auto const extra = error > 0;
                auto const correction = extra ? double_x : 0;
                auto run = quotient + (extra ? 1 : 0);
                error -= correction;
                if (run >= 1) {
                    do {
                        store_pixel(bitmap, position, color);
                        position += pitch;
                    } while (--run != 0);
                }
                position += step;
                auto const finished = counter == limit;
                ++counter;
                if (finished) {
                    break;
                }
            }
        }
        if (quotient + 1 < 0) {
            return;
        }
        for (auto count = half + 1; count != 0; --count) {
            store_pixel(bitmap, position, color);
            position += pitch;
        }
        return;
    }
    auto const quotient = absolute_x / delta_y;
    auto const remainder = absolute_x - quotient * delta_y;
    auto const double_remainder = remainder << 1;
    auto const double_y = delta_y << 1;
    auto const half = engine::half_toward_zero(quotient);
    auto first_run = half + (((remainder != 0 ? 1 : 0) | quotient) & 1);
    auto const odd_bonus = -(quotient & 1) & delta_y;
    auto error = remainder - double_y + odd_bonus;
    auto const horizontal_step = delta_x < 0 ? std::int64_t{-1} : std::int64_t{1};
    if (first_run >= 1) {
        do {
            store_pixel(bitmap, index, color);
            index += horizontal_step;
        } while (--first_run != 0);
    }
    index += pitch;
    if (delta_y > 1) {
        std::int32_t counter = 0;
        auto const limit = delta_y - 2;
        for (;;) {
            error += double_remainder;
            auto const extra = error > 0;
            auto const correction = extra ? double_y : 0;
            auto run = quotient + (extra ? 1 : 0);
            error -= correction;
            if (run >= 1) {
                do {
                    store_pixel(bitmap, index, color);
                    index += horizontal_step;
                } while (--run != 0);
            }
            index += pitch;
            auto const finished = counter == limit;
            ++counter;
            if (finished) {
                break;
            }
        }
    }
    if (quotient + 1 < 0) {
        return;
    }
    for (auto count = half + 1; count != 0; --count) {
        store_pixel(bitmap, index, color);
        index += horizontal_step;
    }
}
}
