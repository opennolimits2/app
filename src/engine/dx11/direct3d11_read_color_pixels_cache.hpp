#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/read_color_pixels_cache.hpp"

#include <cstdint>

namespace engine::dx11 {

struct Direct3D11ReadColorPixelsCache : ReadColorPixelsCache {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging_texture;
    Microsoft::WRL::ComPtr<ID3D11Query> event_query;
    DXGI_FORMAT staging_format = DXGI_FORMAT_UNKNOWN;
    PixelFormat destination_format = PixelFormat::none;

    Direct3D11ReadColorPixelsCache();
    ~Direct3D11ReadColorPixelsCache() override;
    bool start_read(RendererContext* context, FrameBuffer* frame_buffer, std::uint32_t attachment, ViewportRectangle const* viewport, PixelFormat format,
                    bool asynchronous) override;
    bool is_read_complete() const override;
    bool finish_read(void const* unused, bool flip_vertically, void* destination) override;

    ID3D11Texture2D* ensure_staging_texture(DXGI_FORMAT format, std::int32_t staging_width, std::int32_t staging_height);
    static void copy_pixel_rows(std::uint32_t bytes_per_pixel, bool top_down, std::int32_t row_width, std::int32_t row_count, std::uint8_t const* source,
                                std::uint32_t pitch, std::uint8_t* destination);
    static void copy_pixel_rows_swapping_red_and_blue(bool source_bgra, bool destination_bgra, bool top_down, std::int32_t row_width, std::int32_t row_count,
                                                      std::uint8_t const* source, std::uint32_t pitch, std::uint8_t* destination);
};

}
