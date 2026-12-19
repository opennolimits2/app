#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::PNG {
struct PNGBitmapLoaderAndSaver : BitmapLoaderAndSaver {
    explicit PNGBitmapLoaderAndSaver(bool use_minimum_sum_heuristic);

    std::int32_t save(File* file, Bitmap* bitmap, BitmapSaveLayout layout, std::uint8_t level) override;
    char const* extension() const override;
    std::int32_t load(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) const override;

    bool minimum_sum_heuristic = false;
};
}
