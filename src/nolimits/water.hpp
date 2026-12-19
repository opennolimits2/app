#pragma once

#include "engine/bitmap.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/pseudo_number_generator_mt19937.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct GaussianPair {
    float first = 0;
    float second = 0;
};

struct ButterflyElement {
    float cosine;
    float sine;
    float first_index;
    float second_index;
};

struct ButterflyTable {
    std::vector<ButterflyElement> elements;
    std::int32_t stage_count;
    std::int32_t point_count;

    ButterflyElement& element(std::int32_t stage, std::int32_t point);
    ButterflyElement const& element(std::int32_t stage, std::int32_t point) const;
};

GaussianPair next_gaussian_pair(engine::PseudoNumberGeneratorMT19937* generator);
ButterflyTable create_butterfly_table(std::int32_t point_count);
engine::IntrusivePointer<engine::Bitmap> create_butterfly_bitmap(std::int32_t size);
engine::IntrusivePointer<engine::Bitmap> create_ocean_spectrum_bitmap(std::int32_t size, engine::Vector2<float> const* wind, float patch_size, float amplitude,
                                                              float wind_scale);
}
