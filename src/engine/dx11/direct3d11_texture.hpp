#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/dx11/direct3d11_shared_sampler_state.hpp"
#include "engine/texture.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine::dx11 {

struct Direct3D11Texture : Texture {
    static constexpr std::size_t STAGING_TEXTURE_COUNT = 3;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shader_resource_view;
    std::shared_ptr<Direct3D11SharedSamplerState> sampler;
    std::array<Microsoft::WRL::ComPtr<ID3D11Texture2D>, STAGING_TEXTURE_COUNT> staging_textures;
    std::int32_t staging_index = 0;
    std::int32_t frame_identifier = 0;
    D3D11_TEXTURE2D_DESC description = {};
    bool render_target = false;
    bool depth_stencil = false;
    bool dynamic = false;
    bool staged = false;
    bool discardable = false;

    Direct3D11Texture(BitmapSize const* texture_size, PixelFormat texture_format, TextureFlag const* texture_flags, std::uint8_t texture_msaa,
                      D3D11_TEXTURE2D_DESC const& texture_description, ID3D11Texture2D* texture_resource,
                      std::shared_ptr<Direct3D11SharedSamplerState> texture_sampler, ID3D11ShaderResourceView* view,
                      std::array<Microsoft::WRL::ComPtr<ID3D11Texture2D>, STAGING_TEXTURE_COUNT> const& staging, bool swaps_red_and_blue);
    ~Direct3D11Texture() override;
    bool map_pixel_buffer(std::int32_t level, MappedPixels* mapped) override;
    void commit_pixel_buffer() override;
    void set_face_pixels(RendererContext* context, void const* pixels, std::int32_t pitch, bool blue_first, std::int32_t level,
                         std::int32_t face) override;
    void set_pixels(RendererContext* context, void const* pixels, std::int32_t pitch, std::int32_t level, std::int32_t face) override;
    void advance_texture_name() override;
    void unbind_from_texture_units(RendererContext const* context) const override;
    void discard() override;
    void* native_texture_handle() const override;

    static void copy_pixels_swapping_red_and_blue(bool swap, D3D11_MAPPED_SUBRESOURCE const& mapped, void const* pixels, std::int32_t pitch, std::uint32_t width,
                                                  std::uint32_t height);
    static UINT subresource_index(std::int32_t level, std::int32_t face, UINT mip_levels);
    static void level_extent(std::uint32_t width, std::uint32_t height, std::int32_t level, std::uint32_t* level_width, std::uint32_t* level_height);
    static void copy_pixel_rows(D3D11_MAPPED_SUBRESOURCE const& mapped, void const* pixels, std::int32_t pitch, std::uint32_t row_bytes,
                                std::uint32_t height);
};

}
