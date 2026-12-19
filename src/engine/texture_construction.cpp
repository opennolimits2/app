#include "engine/allege.hpp"
#include "engine/graph_tools_bitmap.hpp"
#include "engine/renderer.hpp"
#include "engine/weak_pointer_list.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace engine {
namespace {
constexpr std::int32_t COMPRESSED_BLOCK_EXTENT = 4;

enum class TexelLayout : std::uint8_t {
    none,
    one_byte,
    two_bytes,
    four_bytes,
    eight_bytes,
    sixteen_bytes,
    half_byte_blocks,
    one_byte_blocks,
};

TexelLayout texel_layout(PixelFormat format) {
    switch (format) {
    case PixelFormat::luminance8:
    case PixelFormat::r8:
        return TexelLayout::one_byte;
    case PixelFormat::luminance8_alpha8:
    case PixelFormat::rg8:
    case PixelFormat::bgr5x1:
    case PixelFormat::bgr5a1:
    case PixelFormat::depth16:
        return TexelLayout::two_bytes;
    case PixelFormat::rgbx8:
    case PixelFormat::rgba8:
    case PixelFormat::rgb10a2:
    case PixelFormat::rg16_float:
    case PixelFormat::r32_float:
    case PixelFormat::depth24:
    case PixelFormat::depth32_float:
    case PixelFormat::depth24_stencil8:
        return TexelLayout::four_bytes;
    case PixelFormat::rgba16_float:
    case PixelFormat::rg32_float:
        return TexelLayout::eight_bytes;
    case PixelFormat::rgba32_float:
        return TexelLayout::sixteen_bytes;
    case PixelFormat::dxt1:
    case PixelFormat::dxt1a:
    case PixelFormat::bc4:
        return TexelLayout::half_byte_blocks;
    case PixelFormat::dxt3:
    case PixelFormat::dxt5:
    case PixelFormat::bc5:
        return TexelLayout::one_byte_blocks;
    default:
        return TexelLayout::none;
    }
}

std::int64_t uncompressed_size(std::int32_t width, std::int32_t height, std::int32_t samples, std::uint32_t bytes) {
    auto const texels = static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width) * static_cast<std::uint32_t>(samples);
    return static_cast<std::int32_t>(texels * bytes);
}

std::uint32_t block_texels(std::int32_t width, std::int32_t height) {
    return static_cast<std::uint32_t>(std::max(height, COMPRESSED_BLOCK_EXTENT)) * static_cast<std::uint32_t>(std::max(width, COMPRESSED_BLOCK_EXTENT));
}

}

std::int64_t texture_byte_size(std::int32_t width, std::int32_t height, PixelFormat format, std::uint8_t msaa) {
    std::int32_t samples = msaa;
    Renderer::instance()->get_integer(RendererInteger::multisample_samples, &samples);
    auto const sample_count = std::max(samples, 1);
    switch (texel_layout(format)) {
    case TexelLayout::one_byte:
        return uncompressed_size(width, height, sample_count, 1);
    case TexelLayout::two_bytes:
        return uncompressed_size(width, height, sample_count, 2);
    case TexelLayout::four_bytes:
        return uncompressed_size(width, height, sample_count, 4);
    case TexelLayout::eight_bytes:
        return uncompressed_size(width, height, sample_count, 8);
    case TexelLayout::sixteen_bytes:
        return uncompressed_size(width, height, sample_count, 16);
    case TexelLayout::half_byte_blocks:
        ASSERT(sample_count < 2);
        return block_texels(width, height) >> 1;
    case TexelLayout::one_byte_blocks:
        ASSERT(sample_count < 2);
        return block_texels(width, height);
    case TexelLayout::none:
        return 0;
    }
    return 0;
}

}
