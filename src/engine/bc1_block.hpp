#pragma once

#include "engine/block_compression.hpp"
#include "engine/flags.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct Bc1Block {
    std::array<std::uint16_t, 2> colors = {};
    std::uint32_t indices = 0;

    void encode_block(Vector4<float> const* pixels, bool color_key, float alpha_reference, BlockCompressionFlag flags);
    void encode(Vector4<float> const* pixels, float alpha_reference, BlockCompressionFlag flags);

private:
    using ColorErrors = std::array<Vector3<float>, BLOCK_PIXEL_COUNT>;
    using BlockColors = std::array<Vector4<float>, BLOCK_PIXEL_COUNT>;

    static void diffuse_color_error(ColorErrors& errors, std::size_t index, Vector3<float> const& difference);
    static float add_square(float sum, float value, std::size_t point);
    static std::uint16_t encode_565(Vector3<float> const& color);
    static Vector3<float> decode_565(std::uint16_t value);
    static void optimize_rgb(Vector3<float>* low_result, Vector3<float>* high_result, BlockColors const& points, std::size_t steps, BlockCompressionFlag flags);
};
}
