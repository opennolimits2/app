#include "nolimits/terrain_generate_dialog.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/collada_timer.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/noise.hpp"
#include "engine/parallel_options.hpp"
#include "engine/system.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/unit_system.hpp"
#include "nolimits/unit_system_calls.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <random>
#include <vector>

namespace nolimits {
namespace {
constexpr auto MINIMUM_ROUGHNESS = 0.01;
constexpr auto MAXIMUM_PERCENTAGE = 100.0;
constexpr auto MINIMUM_HEIGHT_LIMIT = -50;
constexpr auto MAXIMUM_HEIGHT_LIMIT = 500;
constexpr auto RANGE_THRESHOLD = 0x1p-22f;
constexpr std::int32_t timer_started = 1;
enum class TerrainGeneratorMode {
    perlin,
    midpoint,
};

}

GenerateTerrainDialog::GenerateTerrainDialog()
    : roughness(1.5), water_percentage(10.0), maximum_height(150.0), smoothing_passes(5.0),
      perlin_size(300.0), perlin_persistence(0.5) {
    engine::FilePath const layout_path("base:data/gui/editor/terrain/terraingeneratewindow.xml");
    load_path(layout_path, true);
}

void GenerateTerrainDialog::release_heights() {
    if (heights.empty()) {
        return;
    }
    heights = {};
    width = 0;
    depth = 0;
}

void GenerateTerrainDialog::help_requested() {
    HelpBrowser::open_page("pages/terraingenerator.html");
}

void GenerateTerrainDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->double_value("roughness.textfield", &roughness);
    exchange->validate_number_range_effect("roughness.textfield", MINIMUM_ROUGHNESS, MAXIMUM_PERCENTAGE);
    exchange->double_value("water.textfield", &water_percentage);
    exchange->validate_number_range_effect("water.textfield", 0.0, MAXIMUM_PERCENTAGE);
    exchange->converted_double("max.textfield", &maximum_height, unit_system().get()->distance_converter());
    exchange->validate_number_range_effect("max.textfield", unit_system().get()->length_to_unit(MINIMUM_HEIGHT_LIMIT),
                                            unit_system().get()->length_to_unit(MAXIMUM_HEIGHT_LIMIT));
    exchange->set_label_text("max.units.label", unit_system().get()->length_unit_name());
    exchange->double_value("filter.textfield", &smoothing_passes);
    exchange->validate_number_range_effect("filter.textfield", 0.0, MAXIMUM_PERCENTAGE);
    exchange->integer("mode.tabview", &mode);
    exchange->double_value("perlinsize.textfield", &perlin_size);
    exchange->validate_number_range_effect("perlinsize.textfield", 1.0, 10000.0);
    exchange->double_value("perlinpersistence.textfield", &perlin_persistence);
    exchange->validate_number_range_effect("perlinpersistence.textfield", MINIMUM_ROUGHNESS, 1.0);
}

void GenerateTerrainDialog::update_controls() {
    Dialog::update_controls();
    if (heights.empty()) {
        auto image_view = find_image_view("preview.image");
        if (image_view.get() != nullptr) {
            auto* const created = new engine::Bitmap();
            engine::IntrusivePointer<engine::Bitmap> bitmap{created};
            engine::BitmapSize const size{.width = 1, .height = 1};
            bitmap->set_size(size);
            bitmap->pixels[0] = 0xff000000u;
            auto image = engine::gui::make_image_bitmap(bitmap.get(), false);
            image_view->set_image(image.get());
        }
    }
    set_view_enabled("gui.ok", !heights.empty());
    if (!heights.empty()) {
        update_preview();
        return;
    }
    generate();
}

bool GenerateTerrainDialog::handle_pressed(engine::gui::GUIObject* source) {
    if (source->has_identifier("generate.button")) {
        generate();
        return true;
    }
    if (source->has_identifier("erode.button")) {
        erode();
        return true;
    }
    return false;
}

void GenerateTerrainDialog::generate() {
    engine::ColladaTimer const total_timer("total", timer_started, engine::LogLevel::verbose);
    release_heights();
    if (transfer_data(true, nullptr)) {
        WaitCursorScope const cursor{engine::gui::is_initialized()};
        auto* const terrain = park->terrain.get();
        if (terrain != nullptr) {
            width = terrain->vertex_count_x;
            depth = terrain->vertex_count_z;
            heights.assign(static_cast<std::size_t>(depth * width), 0.0f);
            {
                engine::ColladaTimer const compute_timer("compute", timer_started, engine::LogLevel::verbose);
                std::mt19937 random(static_cast<std::uint32_t>(engine::System::milliseconds()));
                if (static_cast<TerrainGeneratorMode>(mode) == TerrainGeneratorMode::midpoint) {
                    generate_diamond_square(static_cast<float>(1.0 / roughness), random);
                } else {
                    generate_perlin(static_cast<float>(perlin_size / terrain->vertex_spacing), static_cast<float>(perlin_persistence), random);
                }
            }
            {
                engine::ColladaTimer const filter_timer("filter", timer_started, engine::LogLevel::verbose);
                auto const passes = static_cast<std::int32_t>(std::ceil(smoothing_passes));
                for (std::int32_t pass = 0; pass < passes; ++pass) {
                    filter(0.8f);
                }
            }
            auto minimum = heights[0];
            auto maximum = minimum;
            double scale = 0.0;
            auto factor = 0.0f;
            auto offset = -1.0;
            engine::ColladaTimer sort_timer("sort", timer_started, engine::LogLevel::verbose);
            auto const cell_count = width * depth;
            std::vector<float> sorted(static_cast<std::size_t>(cell_count));
            if (depth >= 1 && width >= 1) {
                auto const* source = heights.data();
                auto* target = sorted.data();
                for (std::int32_t row = 0; row != depth; ++row) {
                    for (std::int32_t column = 0; column != width; ++column) {
                        auto const value = *source++;
                        auto const candidate = value < minimum ? value : minimum;
                        auto const greater = value > maximum;
                        if (greater) {
                            maximum = value;
                        }
                        minimum = greater ? minimum : candidate;
                        *target++ = value;
                    }
                }
            }
            auto const range = maximum - minimum;
            if (range > RANGE_THRESHOLD) {
                scale = static_cast<double>(1.0f / range);
            }
            std::sort(sorted.begin(), sorted.end());
            auto const quantile = static_cast<std::int32_t>(water_percentage * 0.01 * static_cast<double>(cell_count));
            auto index = cell_count > quantile ? quantile : cell_count - 1;
            if (quantile < 0) {
                index = 0;
            }
            if (!(maximum_height <= 0.0)) {
                auto const water_level = sorted[index];
                if (!(std::fabs(maximum - water_level) < RANGE_THRESHOLD)) {
                    if (!(std::fabs(minimum - water_level) < RANGE_THRESHOLD)) {
                        auto const slope = static_cast<float>(maximum_height / static_cast<double>(maximum - water_level));
                        auto const negative_slope = -slope;
                        auto const lowered = (water_level - minimum) * negative_slope;
                        offset = static_cast<double>(lowered);
                        factor = static_cast<float>(maximum_height - offset);
                    } else {
                        factor = static_cast<float>(maximum_height + (-0x1.99999ap-4));
                        offset = 0x1.99999ap-4;
                        if (factor < 0.0f) {
                            factor = 0.0f;
                        }
                    }
                }
            }
            engine::ColladaTimer::finish(&sort_timer, nullptr);
            {
                engine::ColladaTimer const rescale_timer("rescale", timer_started, engine::LogLevel::verbose);
                auto const minimum_double = static_cast<double>(minimum);
                auto const factor_double = static_cast<double>(factor);
                for (auto& cell : heights) {
                    cell = static_cast<float>(offset + scale * (static_cast<double>(cell) - minimum_double) * factor_double);
                }
            }
            {
                engine::ColladaTimer const preview_timer("updatePreview", timer_started, engine::LogLevel::verbose);
                update_preview();
            }
        }
    }
    set_view_enabled("gui.ok", !heights.empty());
}

void GenerateTerrainDialog::erode() {
    if (heights.empty()) {
        return;
    }
    if (!transfer_data(true, nullptr)) {
        return;
    }
    WaitCursorScope const cursor{engine::gui::is_initialized()};
    if (std::ceil(smoothing_passes) > 0.0) {
        std::int32_t pass = 1;
        bool repeat;
        do {
            erode_step();
            auto const completed = static_cast<double>(pass);
            auto const total = std::ceil(smoothing_passes);
            ++pass;
            repeat = total > completed;
        } while (repeat);
    }
    update_preview();
}

void GenerateTerrainDialog::update_preview() {
    auto* const created = new engine::Bitmap();
    engine::IntrusivePointer<engine::Bitmap> bitmap{created};
    engine::BitmapSize const size{.width = width, .height = depth};
    bitmap->set_size(size);
    if (depth >= 1 && width >= 1) {
        auto maximum = 0.0f;
        auto minimum = FLT_MAX;
        for (std::int32_t row = 0; row != depth; ++row) {
            for (std::int32_t column = 0; column != width; ++column) {
                auto const value = heights[row * width + column];
                maximum = value > maximum ? value : maximum;
                minimum = value < minimum ? value : minimum;
            }
        }
        if (width >= 1) {
            minimum = minimum > 0.0f ? minimum : 0.0f;
            auto const range = maximum - minimum;
            for (std::int32_t row = 0; row < depth; ++row) {
                for (std::int32_t column = 0; column < width; ++column) {
                    auto const value = heights[row * width + column];
                    auto const stride = static_cast<std::int64_t>(bitmap->size.width);
                    auto& pixel = bitmap->pixels[static_cast<std::int64_t>(row) * stride + column];
                    if (!(range > RANGE_THRESHOLD)) {
                        pixel = !(value <= 0.0f) ? 0xff003f00u : 0xffff0000u;
                        continue;
                    }
                    if (value <= 0.0f) {
                        pixel = 0xffff0000u;
                        continue;
                    }
                    auto const fraction = (value - minimum) / range;
                    if (fraction <= 0.0f) {
                        pixel = 0xff003f00u;
                    } else if (fraction >= 1.0f) {
                        pixel = 0xff003f00u + 0xc000u;
                    } else {
                        auto const inverse = 1.0f - fraction;
                        auto const lower = 63.0f * inverse;
                        auto const blended = lower + 255.0f * fraction;
                        auto green = static_cast<std::int32_t>(blended);
                        green = green < 255 ? green : 255;
                        green = green > 0 ? green : 0;
                        pixel = 0xff000000u | (static_cast<std::uint32_t>(green) << 8);
                    }
                }
            }
        }
    }
    auto image_view = find_image_view("preview.image");
    if (image_view.get() != nullptr) {
        auto image = engine::gui::make_image_bitmap(bitmap.get(), false);
        image_view->set_image(image.get());
    }
}

namespace {
constexpr auto PERLIN_MINIMUM_SCALE = 0.5f;

constexpr std::int32_t SEED_MASK = 0xffff;

constexpr std::int32_t MAXIMUM_LEVEL = 31;

constexpr auto EDGE_WEIGHT = 2.0f;

float noisy_average(float sum, float amplitude, std::mt19937& random) {
    auto const fraction = static_cast<double>(random()) / static_cast<double>(std::mt19937::max());
    auto const noise = static_cast<float>(fraction - 0.5);
    auto const scaled = amplitude * noise;
    auto const scaled_noise = static_cast<double>(scaled);
    auto const result = static_cast<double>(sum) * 0.25 + scaled_noise;
    return static_cast<float>(result);
}
}

void GenerateTerrainDialog::generate_diamond_square(float inverse_roughness, std::mt19937& random) {
    auto const maximum_size = depth > width ? depth : width;
    std::int32_t exponent = -1;
    std::int32_t cells;
    std::int32_t side;
    do {
        ++exponent;
        cells = std::int32_t{1} << exponent;
        side = cells + 1;
    } while (side < maximum_size);
    auto const count = side * side;
    std::vector<float> buffer(count > 1 ? static_cast<std::uint32_t>(count) : 1u);
    auto const value = [&buffer, side](std::int64_t row, std::int64_t column) -> float& {
        return buffer[static_cast<std::size_t>(row * side + column)];
    };
    if (exponent != 0) {
        auto const decay = std::exp2(static_cast<double>(-inverse_roughness));
        auto amplitude = 1.0f;
        for (std::int32_t level = 0; level != exponent; ++level) {
            if (level != MAXIMUM_LEVEL) {
                std::int64_t const step = cells >> level;
                std::int64_t const half = cells >> (level + 1);
                auto const blocks = std::int32_t{1} << level;
                std::int64_t const block_count = blocks - 1 > 0 ? blocks : 1;
                for (std::int64_t row = 0; row != block_count; ++row) {
                    for (std::int64_t column = 0; column != block_count; ++column) {
                        auto const first = value(row * step, column * step);
                        auto const second = value(row * step, column * step + step);
                        auto const third = value(row * step + step, column * step);
                        auto const fourth = value(row * step + step, column * step + step);
                        auto sum = first + second;
                        sum = sum + third;
                        sum = sum + fourth;
                        value(row * step + half, column * step + half) = noisy_average(sum, amplitude, random);
                    }
                }
                for (std::int64_t row = 0; row != block_count; ++row) {
                    std::int64_t const top = row * step;
                    {
                        auto top_sum = value(top, 0) + value(top, step);
                        top_sum = top_sum + value(top + half, half);
                        auto const above = row != 0 ? value(top - half, half) : value(top + half, half);
                        auto const total = row != 0 ? top_sum + above : above + top_sum;
                        value(top, half) = noisy_average(total, amplitude, random);
                        auto left_sum = value(top, 0) + value(top + step, 0);
                        left_sum = left_sum + value(top + half, half);
                        value(top + half, 0) = noisy_average(value(top + half, half) + left_sum, amplitude, random);
                        auto right_sum = value(top, step) + value(top + step, step);
                        right_sum = right_sum + value(top + half, half);
                        auto const right_total = blocks - 1 == 0 ? value(top + half, half) + right_sum : right_sum + value(top + half, step + half);
                        value(top + half, step) = noisy_average(right_total, amplitude, random);
                        auto bottom_sum = value(top + step, 0) + value(top + step, step);
                        bottom_sum = bottom_sum + value(top + half, half);
                        auto const bottom_total = row == block_count - 1 ? value(top + half, half) + bottom_sum : bottom_sum + value(top + half + step, half);
                        value(top + step, half) = noisy_average(bottom_total, amplitude, random);
                    }
                    for (std::int64_t column = 1; column < blocks; ++column) {
                        std::int64_t const left = column * step;
                        auto top_sum = value(top, left) + value(top, left + step);
                        top_sum = top_sum + value(top + half, left + half);
                        auto const above = row != 0 ? value(top - half, left + half) : value(top + half, left + half);
                        auto const total = row != 0 ? top_sum + above : above + top_sum;
                        value(top, left + half) = noisy_average(total, amplitude, random);
                        auto left_sum = value(top, left) + value(top + step, left);
                        left_sum = left_sum + value(top + half, left + half);
                        left_sum = left_sum + value(top + half, left - half);
                        value(top + half, left) = noisy_average(left_sum, amplitude, random);
                        auto right_sum = value(top, left + step) + value(top + step, left + step);
                        right_sum = right_sum + value(top + half, left + half);
                        auto const right_total = column == blocks - 1 ? value(top + half, left + half) + right_sum : right_sum + value(top + half, left + half + step);
                        value(top + half, left + step) = noisy_average(right_total, amplitude, random);
                        auto bottom_sum = value(top + step, left) + value(top + step, left + step);
                        bottom_sum = bottom_sum + value(top + half, left + half);
                        auto const bottom_total = row == block_count - 1 ? value(top + half, left + half) + bottom_sum : bottom_sum + value(top + half + step, left + half);
                        value(top + step, left + half) = noisy_average(bottom_total, amplitude, random);
                    }
                }
            }
            amplitude = static_cast<float>(decay * static_cast<double>(amplitude));
        }
    }
    auto const first_column_difference = side - width;
    auto const first_row_difference = side - depth;
    auto const offset_x = first_column_difference / 2;
    auto const offset_z = first_row_difference / 2;
    if (depth >= 1 && width >= 1) {
        for (std::int32_t z = 0; z != depth; ++z) {
            for (std::int32_t x = 0; x != width; ++x) {
                heights[static_cast<std::size_t>(z * width + x)] = buffer[static_cast<std::size_t>((offset_z + z) * side + offset_x + x)];
            }
        }
    }
}

void GenerateTerrainDialog::generate_perlin(float scale, float persistence, std::mt19937& random) {
    auto const first_seed = static_cast<std::int32_t>(random());
    auto const second_seed = static_cast<std::int32_t>(random());
    auto const inverse_scale = 1.0 / static_cast<double>(scale);
    auto coarse = static_cast<float>(inverse_scale);
    std::int32_t octaves = 1;
    if (coarse < PERLIN_MINIMUM_SCALE) {
        do {
            ++octaves;
            coarse = coarse + coarse;
        } while (coarse < PERLIN_MINIMUM_SCALE);
    }
    auto const row_seed = first_seed & SEED_MASK;
    auto const column_seed = second_seed & SEED_MASK;
    auto const persistence_double = static_cast<double>(persistence);
    engine::ParallelOptions const parallel{.thread_count = -1, .priority = engine::parallel_priority()};
    auto const columns = width;
    auto* const cells = heights.data();
    for (std::int32_t octave = 0; octave != octaves; ++octave) {
        auto const amplitude = static_cast<float>(std::pow(persistence_double, static_cast<double>(octave)));
        auto const frequency = static_cast<float>(inverse_scale * std::exp2(static_cast<double>(octave)));
        parallel.parallel_for(0, depth, [=](std::int32_t begin, std::int32_t end) {
            for (auto z = begin; z < end; ++z) {
                auto const row_coordinate = frequency * static_cast<float>(z + row_seed);
                auto* const row = cells + static_cast<std::int64_t>(columns) * z;
                for (std::int32_t x = 0; x < columns; ++x) {
                    auto const noise = amplitude * engine::perlin_noise(row_coordinate, frequency * static_cast<float>(x + column_seed));
                    row[x] = octave == 0 ? noise : noise + row[x];
                }
            }
        });
    }
}

void GenerateTerrainDialog::filter(float factor) {
    auto const complement = 1.0f - factor;
    auto const columns = width;
    auto const rows = depth;
    auto* const cells = heights.data();
    engine::ParallelOptions const parallel{.thread_count = -1, .priority = engine::parallel_priority()};
    parallel.parallel_for(0, rows, [=](std::int32_t begin, std::int32_t end) {
        if (columns < 2) {
            return;
        }
        for (auto row = begin; row < end; ++row) {
            auto* const line = cells + static_cast<std::int64_t>(row) * columns;
            for (auto index = columns - 1; index >= 1; --index) {
                line[index] = complement * line[index - 1] + line[index] * factor;
            }
            for (std::int32_t index = 0; index != columns - 1; ++index) {
                line[index] = complement * line[index + 1] + line[index] * factor;
            }
        }
    });
    parallel.parallel_for(0, columns, [=](std::int32_t begin, std::int32_t end) {
        if (rows < 2) {
            return;
        }
        for (auto column = begin; column < end; ++column) {
            auto const at = [&](std::int32_t row) -> float& { return cells[static_cast<std::int64_t>(row) * columns + column]; };
            for (auto row = rows - 1; row >= 1; --row) {
                at(row) = complement * at(row - 1) + at(row) * factor;
            }
            for (std::int32_t row = 0; row != rows - 1; ++row) {
                at(row) = complement * at(row + 1) + at(row) * factor;
            }
        }
    });
}

void GenerateTerrainDialog::erode_step() {
    auto const columns = width;
    auto const rows = depth;
    auto const count = rows * columns;
    std::vector<float> result(static_cast<std::size_t>(count));
    if (rows >= 1 && columns >= 1) {
        std::int32_t row_start = 0;
        for (std::int32_t row = 0; row != rows; ++row) {
            auto const current_row = (rows > row ? row : rows - 1) * columns;
            auto const next_row = (rows <= row + 1 ? rows - 1 : row + 1) * columns;
            auto const previous_row = (rows < row ? rows - 1 : row - 1) * columns;
            for (std::int32_t column = 0; column != columns; ++column) {
                auto const left = column == 0 ? 0 : (columns < column ? columns - 1 : column - 1);
                auto const middle = columns > column ? column : columns - 1;
                auto const right = columns <= column + 1 ? columns - 1 : column + 1;
                std::int32_t above_left;
                std::int32_t above_middle;
                std::int32_t above_right;
                if (row != 0) {
                    above_left = previous_row + left;
                    above_middle = previous_row + middle;
                    above_right = previous_row + right;
                } else {
                    above_left = left;
                    above_middle = middle;
                    above_right = right;
                }
                auto const* const cells = heights.data();
                auto sum = cells[above_middle] * EDGE_WEIGHT + cells[above_left];
                sum = cells[above_right] + sum;
                sum = cells[current_row + left] * EDGE_WEIGHT + sum;
                sum = cells[current_row + middle] * EDGE_WEIGHT + sum;
                sum = cells[current_row + right] * EDGE_WEIGHT + sum;
                sum = cells[next_row + left] + sum;
                sum = cells[next_row + middle] * EDGE_WEIGHT + sum;
                sum = cells[next_row + right] + sum;
                result[static_cast<std::size_t>(row_start + column)] = sum * 0.071428575f;
            }
            row_start += columns;
        }
    }
    std::ranges::copy(result, heights.begin());
}
}
