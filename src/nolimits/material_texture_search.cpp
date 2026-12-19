#include "nolimits/material_cache.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/log_function.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace nolimits {
namespace {
constexpr std::size_t TILE_COUNT = 4;
constexpr std::size_t INDEX_BUFFER_SIZE = 0x100;
constexpr float SEAM_HALF_PIXEL = 0.5f;
constexpr float QUARTER_WEIGHT = 0.25f;

void compose_variant_path(engine::FilePath& path, engine::FilePath const& base_path, char const* map_name, char const* suffix, bool directory_layout,
                          bool numbered_variants, char const* index_text, char const* extension) {
    path.assign(base_path);
    if (directory_layout) {
        path.append_component(map_name);
        if (numbered_variants) {
            path.append(index_text);
        }
        path.append(suffix);
        if (!numbered_variants) {
            path.append(index_text);
        }
    } else {
        path.remove_extension();
        path.append("_");
        path.append(map_name);
        path.append(suffix);
        path.append(index_text);
    }
    path.append(extension);
}

std::int64_t pixel_index(std::int64_t row, std::int32_t stride, std::int64_t column) {
    return row * static_cast<std::int64_t>(stride) + column;
}

engine::IntrusivePointer<engine::Bitmap> new_bitmap() {
    auto* const created = new engine::Bitmap();
    return engine::IntrusivePointer<engine::Bitmap>{created};
}

bool generate_quad_texture(engine::JobState& job, std::array<engine::FilePath, TILE_COUNT> const& tiles, engine::FilePath& found_path) {
    auto first = engine::load_bitmap(job, tiles[0]);
    if (first.get() == nullptr) {
        return false;
    }
    auto const tile_width = first->size.width;
    auto const tile_height = first->size.height;
    auto second = engine::load_bitmap(job, tiles[1]);
    if (second.get() == nullptr) {
        return false;
    }
    if (tile_width != second->size.width || tile_height != second->size.height) {
        return false;
    }
    auto third = engine::load_bitmap(job, tiles[2]);
    if (third.get() == nullptr) {
        return false;
    }
    if (tile_width != third->size.width || tile_height != third->size.height) {
        return false;
    }
    auto fourth = engine::load_bitmap(job, tiles[3]);
    if (fourth.get() == nullptr) {
        return false;
    }
    if (tile_width != fourth->size.width || tile_height != fourth->size.height) {
        return false;
    }
    if (tile_width < 1 || tile_height < 1) {
        return false;
    }
    engine::IntrusivePointer<engine::Bitmap> quadrants;
    auto saver = engine::create_png_bitmap_loader_and_saver(false);
    auto output = engine::create_bitmap();
    quadrants = new_bitmap();
    auto* const combined = quadrants.get();
    combined->set_size({tile_width * 2, tile_height * 2});
    auto const combined_stride = combined->size.width;
    for (std::int64_t row = 0; row < tile_height; ++row) {
        for (std::int64_t column = 0; column < tile_width; ++column) {
            combined->pixels[pixel_index(row, combined_stride, column)] =
                first->pixels[pixel_index(row, first->size.width, column)];
        }
    }
    for (std::int64_t row = 0; row < tile_height; ++row) {
        for (std::int64_t column = 0; column < tile_width; ++column) {
            combined->pixels[pixel_index(row, combined_stride, tile_width + column)] =
                second->pixels[pixel_index(row, second->size.width, column)];
        }
    }
    for (std::int64_t row = 0; row < tile_height; ++row) {
        for (std::int64_t column = 0; column < tile_width; ++column) {
            combined->pixels[pixel_index(tile_height + row, combined_stride, column)] =
                third->pixels[pixel_index(row, third->size.width, column)];
        }
    }
    for (std::int64_t row = 0; row < tile_height; ++row) {
        for (std::int64_t column = 0; column < tile_width; ++column) {
            combined->pixels[pixel_index(tile_height + row, combined_stride, tile_width + column)] =
                fourth->pixels[pixel_index(row, fourth->size.width, column)];
        }
    }
    auto const combined_width = combined->size.width;
    auto const combined_height = combined->size.height;
    output->set_size({combined_width, combined_height});
    auto const width_bias = combined_width < 0 ? combined_width + 1 : combined_width;
    auto const height_bias = combined_height < 0 ? combined_height + 3 : combined_height;
    auto const height_even = combined_height < 0 ? combined_height + 1 : combined_height;
    if (combined_width >= 2 && combined_height >= 2 && combined_height >= 4) {
        auto const half_width = width_bias >> 1;
        auto const half_height = height_even >> 1;
        auto const quarter_height = height_bias >> 2;
        auto averaged = new_bitmap();
        averaged->set_size({half_width, half_height});
        std::array<float, 4> const quarter_weights = {QUARTER_WEIGHT, QUARTER_WEIGHT, QUARTER_WEIGHT, QUARTER_WEIGHT};
        for (std::int64_t row = 0; row < half_height; ++row) {
            for (std::int64_t column = 0; column < half_width; ++column) {
                auto const* const source = combined->pixels.get();
                std::array<engine::PackedColor, 4> const samples = {
                    engine::PackedColor{source[pixel_index(row, combined_stride, column)]},
                    engine::PackedColor{source[pixel_index(row, combined_stride, half_width + column)]},
                    engine::PackedColor{source[pixel_index(half_height + row, combined_stride, column)]},
                    engine::PackedColor{source[pixel_index(half_height + row, combined_stride, half_width + column)]}};
                averaged->pixels[pixel_index(row, averaged->size.width, column)] =
                    engine::mix_linear_colors(4, quarter_weights.data(), samples.data());
            }
        }
        engine::IntrusivePointer<engine::Bitmap> faded;
        faded = new_bitmap();
        faded->set_size({half_width, half_height});
        auto const quarter_scale = static_cast<float>(quarter_height);
        for (std::int64_t row = 0; row < half_height; ++row) {
            auto const shifted = quarter_height + row;
            auto const wrapped = shifted - (shifted / half_height) * half_height;
            auto const offset = static_cast<float>(static_cast<std::int32_t>(row - quarter_height)) + SEAM_HALF_PIXEL;
            auto const distance = std::fabs(offset) / quarter_scale;
            auto const fraction = 1.0f - distance;
            auto const limited = std::fmin(fraction, 1.0f);
            auto const first_weight = fraction > 0.0f ? limited : 0.0f;
            auto const second_weight = 1.0f - first_weight;
            for (std::int64_t column = 0; column < half_width; ++column) {
                std::array<engine::PackedColor, 2> const samples = {
                    engine::PackedColor{averaged->pixels[pixel_index(row, averaged->size.width, column)]},
                    engine::PackedColor{averaged->pixels[pixel_index(wrapped, averaged->size.width, column)]}};
                std::array<float, 2> const weights = {first_weight, second_weight};
                faded->pixels[pixel_index(row, faded->size.width, column)] =
                    engine::mix_linear_colors(2, weights.data(), samples.data());
            }
        }
        if (combined_height >= 1 && combined_width >= 1) {
            for (std::int64_t row = 0; row < combined_height; ++row) {
                auto const wrapped = row - (row / half_height) * half_height;
                auto const offset = static_cast<float>(static_cast<std::int32_t>(wrapped - quarter_height)) + SEAM_HALF_PIXEL;
                auto const distance = std::fabs(offset) / quarter_scale;
                auto const fraction = (1.0f - distance) * 5.0f;
                auto const limited = std::fmin(fraction, 1.0f);
                auto const first_weight = fraction > 0.0f ? limited : 0.0f;
                auto const second_weight = 1.0f - first_weight;
                for (std::int64_t column = 0; column < combined_width; ++column) {
                    auto const faded_column = column - (column / half_width) * half_width;
                    std::array<engine::PackedColor, 2> const samples = {
                        engine::PackedColor{combined->pixels[pixel_index(row, combined_stride, column)]},
                        engine::PackedColor{faded->pixels[pixel_index(wrapped, faded->size.width, faded_column)]}};
                    std::array<float, 2> const weights = {first_weight, second_weight};
                    output->pixels[pixel_index(row, output->size.width, column)] =
                        engine::mix_linear_colors(2, weights.data(), samples.data());
                }
            }
        }
    }
    found_path.remove_extension();
    found_path.append(saver->extension());
    engine::FilePath save_path = found_path;
    std::string protocol;
    save_path.get_protocol(protocol);
    auto saved = false;
    if (!protocol.empty() && protocol != "base") {
        engine::log_warning("Unknown locator for quad tile generator: %s\n", protocol.c_str());
        found_path.clear();
    } else {
        if (!protocol.empty()) {
            save_path.remove_protocol();
            save_path.prepend_path(engine::application_directory());
        }
        if (saver->save_to_file(output.get(), save_path, false, true, 0xff) != 0) {
            found_path.clear();
        } else {
            saved = true;
        }
    }
    return saved;
}
}

bool find_material_texture_with_extension(engine::JobState& job, engine::FilePath const& base_path, char const* map_name, char const* suffix,
                                          bool directory_layout, bool numbered_variants, bool generate_missing, char const* extension,
                                          engine::FilePath& found_path) {
    found_path.assign(base_path);
    if (directory_layout) {
        found_path.append_component(map_name);
    } else {
        found_path.remove_extension();
        found_path.append("_");
        found_path.append(map_name);
    }
    found_path.append(suffix);
    found_path.append(extension);
    auto const exists = engine::File::path_exists(found_path);
    if (!generate_missing || exists) {
        return exists;
    }
    std::array<engine::FilePath, TILE_COUNT> tiles;
    std::array<char, INDEX_BUFFER_SIZE> index_text;
    for (std::size_t index = 0; index < TILE_COUNT; ++index) {
        std::snprintf(index_text.data(), index_text.size(), "%d", static_cast<int>(index + 1));
        compose_variant_path(tiles[index], base_path, map_name, suffix, directory_layout, numbered_variants, index_text.data(), extension);
        if (index == 0) {
            if (!engine::File::path_exists(tiles[0])) {
                return false;
            }
            continue;
        }
        if (!engine::File::path_exists(tiles[index])) {
            tiles[index].assign(tiles[0]);
            if (!engine::File::path_exists(tiles[index])) {
                return false;
            }
        }
    }
    engine::log_verbose("Regenerating quad texture from 4 tile textures '%s %s %s %s'...\n", tiles[0].text.c_str(), tiles[1].text.c_str(),
                      tiles[2].text.c_str(), tiles[3].text.c_str());
    if (!generate_quad_texture(job, tiles, found_path)) {
        found_path.clear();
        return false;
    }
    engine::log_verbose("Successfully created %s\n", found_path.text.c_str());
    return true;
}
}
