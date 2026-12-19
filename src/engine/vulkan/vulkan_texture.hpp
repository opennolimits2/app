#pragma once

#include "engine/texture.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_attachment.hpp"
#include "engine/vulkan/vulkan_buffer.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"
#include "engine/vulkan/vulkan_format_table.hpp"
#include "engine/vulkan/vulkan_image.hpp"
#include "engine/vulkan/vulkan_sampler_parameters.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace engine {
struct TextureImageLevels;
}

namespace engine::vulkan {

struct VulkanRenderer;

struct VulkanTexture : Texture {
    static constexpr std::size_t STAGING_COUNT = 3;
    static constexpr std::uint64_t STAGING_ALIGNMENT = 16;
    static std::shared_ptr<VulkanTexture> create(VulkanRenderer& renderer, std::int32_t side_count, TextureImageLevels const* sides, TextureFlag* flags,
                                                 std::uint8_t msaa);
    static std::int8_t texture_filter(TextureFlag const* flags);

    VulkanTexture(BitmapSize const* texture_size, PixelFormat texture_format, TextureFlag const* texture_flags, std::uint8_t texture_msaa,
                  VulkanFormatEntry const& format_entry);
    ~VulkanTexture() override;
    bool map_pixel_buffer(std::int32_t level, MappedPixels* mapped) override;
    void commit_pixel_buffer() override;
    void set_face_pixels(RendererContext* context, void const* pixels, std::int32_t pitch, bool blue_first, std::int32_t level,
                         std::int32_t face) override;
    void set_pixels(RendererContext* context, void const* pixels, std::int32_t pitch, std::int32_t level, std::int32_t face) override;
    void advance_texture_name() override;
    void unbind_from_texture_units(RendererContext const* context) const override;
    void discard() override;
    void* native_texture_handle() const override;
    std::uint32_t texture_name() const override;

    VkSampler sampler(std::int32_t filtering_level, float lod_bias) const;
    VulkanAttachment attachment();
    void level_extent(std::int32_t level, std::uint32_t* level_width, std::uint32_t* level_height) const;

    VulkanFormatEntry format_entry;
    mutable VulkanImage image;
    VulkanDeviceObject<VkImageView> sampled_view;
    VulkanDeviceObject<VkImageView> attachment_view;
    VulkanSamplerParameters sampler_parameters;
    VkImageLayout sampled_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    std::uint32_t identifier = 0;
    bool render_target = false;
    bool depth_stencil = false;
    bool cube = false;
    bool streaming = false;
    std::array<VulkanBuffer, STAGING_COUNT> staging_buffers;
    std::array<std::uint32_t, STAGING_COUNT> staging_dirty_levels = {};
    std::array<std::uint64_t, STAGING_COUNT> staging_completion_values = {};
    std::vector<std::uint64_t> staging_level_offsets;
    std::int32_t staging_index = 0;

private:
    static std::uint64_t aligned(std::uint64_t value);
    static void copy_rows(std::byte* destination, std::uint32_t destination_row_bytes, void const* pixels, std::int32_t pitch, std::uint32_t width,
                          std::uint32_t row_bytes, std::uint32_t height, bool swap_red_and_blue);
    void write_level(void const* pixels, std::int32_t pitch, std::uint32_t bytes_per_pixel, bool swap, std::int32_t level, std::int32_t face);
    VulkanBuffer& writable_staging_buffer();
    void record_update(VkBuffer source, std::span<VkBufferImageCopy const> regions);
};

}
