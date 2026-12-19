#include "engine/vulkan/vulkan_texture.hpp"

#include "engine/allege.hpp"
#include "engine/engine_option.hpp"
#include "engine/graph_tools_bitmap.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_image_levels.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <span>
#include <utility>

namespace engine::vulkan {

namespace {

std::atomic<std::uint32_t> next_identifier = 1;

}

std::uint64_t VulkanTexture::aligned(std::uint64_t value) {
    return (value + STAGING_ALIGNMENT - 1) / STAGING_ALIGNMENT * STAGING_ALIGNMENT;
}

std::int8_t VulkanTexture::texture_filter(TextureFlag const* flags) {
    auto const value = *flags;
    if (has_flag(value, TextureFlag::point_filter)) {
        return -2;
    }
    auto* const renderer = Renderer::instance();
    auto const automatic_mipmaps = renderer->get_boolean(RendererBoolean::automatic_mipmaps) && has_flag(value, TextureFlag::automatic_mipmaps);
    if (!has_flag(value, TextureFlag::mipmaps) && !automatic_mipmaps) {
        return -1;
    }
    if (has_flag(value, TextureFlag::anisotropic_filter)) {
        std::int32_t anisotropy = 0;
        renderer->get_integer(RendererInteger::maximum_anisotropy, &anisotropy);
        return anisotropy > 1 ? static_cast<std::int8_t>(anisotropy) : std::int8_t{1};
    }
    if (!has_flag(value, TextureFlag::bilinear_filter | TextureFlag::trilinear_filter)) {
        return static_cast<std::int8_t>(texture_anisotropy_value());
    }
    return has_flag(value, TextureFlag::trilinear_filter) ? std::int8_t{1} : std::int8_t{0};
}

VulkanTexture::VulkanTexture(BitmapSize const* texture_size, PixelFormat texture_format, TextureFlag const* texture_flags, std::uint8_t texture_msaa,
                             VulkanFormatEntry const& entry)
    : Texture(texture_size, texture_format, texture_flags, texture_msaa, entry.swaps_red_and_blue), format_entry(entry),
      identifier(next_identifier.fetch_add(1)) {}

VulkanTexture::~VulkanTexture() {
    auto* const renderer = VulkanRenderer::instance();
    if (renderer == nullptr) {
        return;
    }
    if (image.get() != VK_NULL_HANDLE) {
        renderer->deletion_queue.retire(std::move(image));
    }
    if (sampled_view.get() != VK_NULL_HANDLE) {
        renderer->deletion_queue.retire(std::move(sampled_view));
    }
    if (attachment_view.get() != VK_NULL_HANDLE) {
        renderer->deletion_queue.retire(std::move(attachment_view));
    }
    for (auto& buffer : staging_buffers) {
        if (buffer.valid()) {
            renderer->deletion_queue.retire(std::move(buffer));
        }
    }
}

void VulkanTexture::level_extent(std::int32_t level, std::uint32_t* level_width, std::uint32_t* level_height) const {
    *level_width = std::max(static_cast<std::uint32_t>(size.width) >> level, 1u);
    *level_height = std::max(static_cast<std::uint32_t>(size.height) >> level, 1u);
}

VulkanAttachment VulkanTexture::attachment() {
    return {.image = &image, .view = attachment_view.get(), .aspects = format_entry.aspects, .format = format_entry.format, .samples = samples};
}

VkSampler VulkanTexture::sampler(std::int32_t filtering_level, float lod_bias) const {
    return VulkanRenderer::instance()->sampler_cache.obtain(sampler_parameters, filtering_level, lod_bias);
}

std::shared_ptr<VulkanTexture> VulkanTexture::create(VulkanRenderer& renderer, std::int32_t side_count, TextureImageLevels const* sides,
                                                     TextureFlag* flags, std::uint8_t msaa) {
    auto const validation_flags = *flags;
    if (!renderer.validate_texture_parameters(side_count, sides, &validation_flags, msaa)) {
        return {};
    }
    auto mip_levels = static_cast<std::uint32_t>(sides->count);
    ASSERT(mip_levels >= 1);
    auto pixel_format = sides->level_format(0);
    auto const requested_flags = *flags;
    auto const level_size = sides->level_size(0);
    auto const width = static_cast<std::uint32_t>(level_size.width);
    auto const height = static_cast<std::uint32_t>(level_size.height);
    auto const non_power_of_two = width == 0 || (width & (width - 1)) != 0 || height == 0 || (height & (height - 1)) != 0;
    auto const streaming_requested = has_flag(requested_flags, TextureFlag::streaming);
    auto const cube = has_flag(requested_flags, TextureFlag::cube_map);
    auto const array = has_flag(requested_flags, TextureFlag::array);
    auto const layer_count = cube || array ? static_cast<std::uint32_t>(side_count) : 1u;
    auto render_target_requested = has_flag(requested_flags, TextureFlag::render_target);
    auto const automatic_mipmaps = has_flag(requested_flags, TextureFlag::automatic_mipmaps);
    auto const comparison = has_flag(requested_flags, TextureFlag::depth_compare);
    auto const srgb = has_flag(requested_flags, TextureFlag::srgb);
    auto filter = texture_filter(&requested_flags);
    auto const depth = is_depth_format(pixel_format);
    if (depth) {
        if (filter >= 0) {
            filter = -1;
        }
        if (pixel_format == PixelFormat::depth16) {
            pixel_format = PixelFormat::depth24;
        }
    }
    if (non_power_of_two && filter >= 0) {
        filter = -1;
    }
    if (mip_levels < 2 && !automatic_mipmaps && filter >= 0) {
        filter = -1;
    }
    auto const generate_mipmaps = filter >= 0 && automatic_mipmaps;
    auto const multisampled = msaa >= 1 && msaa <= 0xfe;
    if (multisampled && !(filter == -2 && !generate_mipmaps)) {
        log_warning("Multisample texture must have point sampling\n");
        return {};
    }
    auto const& entry = renderer.format_table.entry(pixel_format, srgb && !depth);
    if (!entry.usable()) {
        log_error("createTexture: Internal Error: Invalid pixel format %s\n", pixel_format_name(pixel_format).c_str());
        return {};
    }
    auto texture_msaa = msaa;
    auto const samples = renderer.multisample_count(&texture_msaa);
    auto const generate_mip_chain = generate_mipmaps && mip_levels == 1 && !entry.compressed() && !depth && samples == VK_SAMPLE_COUNT_1_BIT &&
                                    entry.blit_source() && entry.blit_destination() && entry.linear_filter();
    if (generate_mip_chain) {
        mip_levels = static_cast<std::uint32_t>(GraphTools::mipmap_level_count(level_size));
    }
    VulkanSamplerParameters parameters = {
        .address_modes =
            {
                has_flag(requested_flags, TextureFlag::clamp_s) ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT,
                has_flag(requested_flags, TextureFlag::clamp_t) ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT,
                has_flag(requested_flags, TextureFlag::clamp_r) ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT,
            },
        .compare = comparison,
        .global_filtering = !has_flag(requested_flags, TextureFlag::point_filter | texture_filter_flags) && filter >= 0,
        .base_level_only = filter < 0,
    };
    if (filter >= 2) {
        parameters.min_filter = VK_FILTER_LINEAR;
        parameters.mag_filter = VK_FILTER_LINEAR;
        parameters.mipmap_mode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        parameters.anisotropy = static_cast<float>(filter);
    } else if (filter == 1) {
        parameters.min_filter = VK_FILTER_LINEAR;
        parameters.mag_filter = VK_FILTER_LINEAR;
        parameters.mipmap_mode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    } else if (filter == 0 || filter == -1) {
        parameters.min_filter = VK_FILTER_LINEAR;
        parameters.mag_filter = VK_FILTER_LINEAR;
    }
    if (!entry.linear_filter()) {
        parameters.min_filter = VK_FILTER_NEAREST;
        parameters.mag_filter = VK_FILTER_NEAREST;
        parameters.mipmap_mode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        parameters.anisotropy = 1.0f;
        parameters.global_filtering = false;
    }
    auto const staged = !depth && !render_target_requested && streaming_requested && !cube && !array;
    VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (depth) {
        usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    } else if (render_target_requested) {
        if (!entry.color_attachment()) {
            log_error("createTexture: pixel format %s cannot be a render target\n", pixel_format_name(pixel_format).c_str());
            return {};
        }
        usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    }
    VkImageCreateInfo const description = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .flags = cube ? VkImageCreateFlags{VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT} : VkImageCreateFlags{0},
        .imageType = VK_IMAGE_TYPE_2D,
        .format = entry.format,
        .extent = {.width = width, .height = height, .depth = 1},
        .mipLevels = mip_levels,
        .arrayLayers = layer_count,
        .samples = samples,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    auto created_image = VulkanImage::create(renderer.allocator_handle(), description, false);
    if (!created_image.has_value()) {
        log_detail("Width: %d, Height: %d, PixelFormat: %s, Flags: %d, MSAA: %d\n", static_cast<int>(width), static_cast<int>(height),
                   pixel_format_name(sides->level_format(0)).c_str(), static_cast<int>(*flags), static_cast<int>(texture_msaa));
        return {};
    }
    auto const device = renderer.device_handle();
    VkImageViewCreateInfo const sampled_description = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = created_image->get(),
        .viewType = cube ? VK_IMAGE_VIEW_TYPE_CUBE : array ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D,
        .format = entry.format,
        .components = entry.swizzle,
        .subresourceRange =
            {
                .aspectMask = depth ? VkImageAspectFlags{VK_IMAGE_ASPECT_DEPTH_BIT} : entry.aspects,
                .levelCount = mip_levels,
                .layerCount = layer_count,
            },
    };
    VkImageView sampled_handle = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateImageView(device, &sampled_description, nullptr, &sampled_handle), "vkCreateImageView")) {
        return {};
    }
    VulkanDeviceObject<VkImageView> sampled(device, sampled_handle, vkDestroyImageView);
    VulkanDeviceObject<VkImageView> attached;
    if (depth || render_target_requested) {
        VkImageViewCreateInfo const attachment_description = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = created_image->get(),
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = entry.format,
            .subresourceRange = {.aspectMask = entry.aspects, .levelCount = 1, .layerCount = 1},
        };
        VkImageView attachment_handle = VK_NULL_HANDLE;
        if (!VulkanResult::succeeded(vkCreateImageView(device, &attachment_description, nullptr, &attachment_handle), "vkCreateImageView")) {
            return {};
        }
        attached = VulkanDeviceObject<VkImageView>(device, attachment_handle, vkDestroyImageView);
    }
    auto const sampled_layout = depth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    auto const sampled_aspects = entry.aspects;
    auto& uploader = renderer.uploader;
    auto const* const first_level = sides->levels[0].get();
    auto const has_initial_data = first_level != nullptr && first_level->data() != nullptr && first_level->format != PixelFormat::none;
    auto uploaded = true;
    if (has_initial_data) {
        std::vector<std::byte> data;
        std::vector<VkBufferImageCopy> regions;
        std::vector<std::unique_ptr<TextureImage>> converted_images;
        for (std::int32_t side = 0; side < side_count; ++side) {
            for (std::uint32_t level = 0; level < static_cast<std::uint32_t>(sides[side].count); ++level) {
                auto const* const image = sides[side].levels[level].get();
                if (image == nullptr || image->data() == nullptr) {
                    continue;
                }
                auto& converted = converted_images.emplace_back(std::make_unique<TextureImage>());
                convert_image_formats(image->format, image->size.width, image->size.height, entry.upload_format, image->data(), image->pitch,
                                      image->data_size, converted.get(), true);
                auto const level_width = static_cast<std::uint32_t>(image->size.width);
                auto const level_height = static_cast<std::uint32_t>(image->size.height);
                auto const row_bytes = entry.row_bytes(level_width);
                auto const rows = (level_height + entry.block_extent - 1) / entry.block_extent;
                if (converted->data() == nullptr || converted->pitch < static_cast<std::int32_t>(row_bytes)) {
                    log_error("createTexture: cannot convert level %u of side %d\n", level, static_cast<int>(side));
                    uploaded = false;
                    break;
                }
                auto const offset = aligned(data.size());
                data.resize(offset + static_cast<std::size_t>(row_bytes) * rows);
                for (std::uint32_t row = 0; row < rows; ++row) {
                    std::memcpy(data.data() + offset + static_cast<std::size_t>(row) * row_bytes,
                                converted->data() + static_cast<std::size_t>(row) * static_cast<std::size_t>(converted->pitch), row_bytes);
                }
                regions.push_back({
                    .bufferOffset = offset,
                    .bufferRowLength = entry.row_texels(level_width),
                    .bufferImageHeight = 0,
                    .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = level, .baseArrayLayer = static_cast<std::uint32_t>(side), .layerCount = 1},
                    .imageOffset = {},
                    .imageExtent = {.width = level_width, .height = level_height, .depth = 1},
                });
            }
        }
        if (uploaded) {
            uploaded = uploader.upload_to_image(*created_image, sampled_aspects, sampled_layout, data, regions, generate_mip_chain);
        }
    } else if (render_target_requested && samples == VK_SAMPLE_COUNT_1_BIT) {
        uploaded = uploader.clear_image(*created_image, sampled_aspects, sampled_layout);
    } else {
        uploaded = uploader.transition_image(*created_image, sampled_aspects, sampled_layout);
    }
    if (!uploaded) {
        return {};
    }
    auto texture_flags = *flags;
    if (samples != VK_SAMPLE_COUNT_1_BIT) {
        *flags |= TextureFlag::multisample;
        texture_flags = *flags;
    }
    auto texture = std::make_shared<VulkanTexture>(&level_size, pixel_format, &texture_flags, texture_msaa, entry);
    texture->image = std::move(*created_image);
    texture->sampled_view = std::move(sampled);
    texture->attachment_view = std::move(attached);
    texture->sampler_parameters = parameters;
    texture->sampled_layout = sampled_layout;
    texture->samples = samples;
    texture->render_target = render_target_requested;
    texture->depth_stencil = depth;
    texture->cube = cube;
    texture->streaming = staged;
    if (staged) {
        std::uint64_t total = 0;
        for (std::uint32_t level = 0; level < mip_levels; ++level) {
            std::uint32_t level_width = 0;
            std::uint32_t level_height = 0;
            texture->level_extent(static_cast<std::int32_t>(level), &level_width, &level_height);
            texture->staging_level_offsets.push_back(total);
            total = aligned(total + entry.level_bytes(level_width, level_height));
        }
        for (auto& buffer : texture->staging_buffers) {
            auto staging = VulkanBuffer::create(renderer.allocator_handle(), total, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VulkanBuffer::Access::host_write);
            if (!staging.has_value() || staging->data() == nullptr) {
                return {};
            }
            std::memset(staging->data(), 0, total);
            buffer = std::move(*staging);
        }
    }
    return texture;
}

void VulkanTexture::copy_rows(std::byte* destination, std::uint32_t destination_row_bytes, void const* pixels, std::int32_t pitch, std::uint32_t width,
                              std::uint32_t row_bytes, std::uint32_t height, bool swap_red_and_blue) {
    auto const* source = static_cast<std::uint8_t const*>(pixels);
    for (std::uint32_t row = 0; row < height; ++row) {
        auto* const target = reinterpret_cast<std::uint8_t*>(destination) + static_cast<std::size_t>(row) * destination_row_bytes;
        if (!swap_red_and_blue) {
            std::memcpy(target, source, row_bytes);
        } else {
            for (std::uint32_t column = 0; column < width; ++column) {
                auto const* const pixel = source + static_cast<std::size_t>(column) * 4;
                auto* const output = target + static_cast<std::size_t>(column) * 4;
                output[0] = pixel[2];
                output[1] = pixel[1];
                output[2] = pixel[0];
                output[3] = pixel[3];
            }
        }
        source += pitch;
    }
}

void VulkanTexture::write_level(void const* pixels, std::int32_t pitch, std::uint32_t bytes_per_pixel, bool swap, std::int32_t level, std::int32_t face) {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    level_extent(level, &width, &height);
    auto const row_bytes = width * bytes_per_pixel;
    auto& renderer = *VulkanRenderer::instance();
    if (streaming) {
        auto& buffer = writable_staging_buffer();
        copy_rows(buffer.data() + staging_level_offsets[static_cast<std::size_t>(level)], row_bytes, pixels, pitch, width, row_bytes, height, swap);
        staging_dirty_levels[static_cast<std::size_t>(staging_index)] |= 1u << level;
        return;
    }
    auto const staging_bytes = static_cast<VkDeviceSize>(row_bytes) * height;
    auto staging = VulkanBuffer::create(renderer.allocator_handle(), staging_bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VulkanBuffer::Access::host_write);
    if (!staging.has_value() || staging->data() == nullptr) {
        log_error("updateFromMem: cannot create staging buffer\n");
        return;
    }
    copy_rows(staging->data(), row_bytes, pixels, pitch, width, row_bytes, height, swap);
    staging->flush(0, staging_bytes);
    VkBufferImageCopy const region = {
        .bufferOffset = 0,
        .bufferRowLength = width,
        .bufferImageHeight = 0,
        .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                             .mipLevel = static_cast<std::uint32_t>(level),
                             .baseArrayLayer = face < 0 ? 0u : static_cast<std::uint32_t>(face),
                             .layerCount = 1},
        .imageOffset = {},
        .imageExtent = {.width = width, .height = height, .depth = 1},
    };
    record_update(staging->get(), std::span(&region, 1));
    renderer.deletion_queue.retire(std::move(*staging));
}

VulkanBuffer& VulkanTexture::writable_staging_buffer() {
    auto const slot = static_cast<std::size_t>(staging_index);
    VulkanRenderer::instance()->wait_for_completion(staging_completion_values[slot]);
    return staging_buffers[slot];
}

void VulkanTexture::record_update(VkBuffer source, std::span<VkBufferImageCopy const> regions) {
    auto* const commands = VulkanRenderer::instance()->update_commands(image, sampled_layout);
    if (commands == VK_NULL_HANDLE) {
        return;
    }
    image.copy_from_buffer(commands, source, format_entry.aspects, regions);
    image.transition(commands, sampled_layout, format_entry.aspects);
}

bool VulkanTexture::map_pixel_buffer(std::int32_t level, MappedPixels* mapped) {
    if (!streaming || level < 0 || static_cast<std::size_t>(level) >= staging_level_offsets.size()) {
        log_warning("mapUpdate: not implemented dynamic texture type\n");
        return false;
    }
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    level_extent(level, &width, &height);
    auto& buffer = writable_staging_buffer();
    mapped->pixels = buffer.data() + staging_level_offsets[static_cast<std::size_t>(level)];
    mapped->row_bytes = format_entry.row_bytes(width);
    staging_dirty_levels[static_cast<std::size_t>(staging_index)] |= 1u << level;
    return true;
}

void VulkanTexture::commit_pixel_buffer() {
    if (streaming) {
        staging_buffers[static_cast<std::size_t>(staging_index)].flush(0, VK_WHOLE_SIZE);
    }
}

void VulkanTexture::set_face_pixels(RendererContext*, void const* pixels, std::int32_t pitch, bool blue_first, std::int32_t level,
                                    std::int32_t face) {
    ASSERT(pitch != 0);
    ASSERT((pitch & 3) == 0);
    auto const swap = blue_first != swap_red_and_blue;
    if (!has_flag(flags, TextureFlag::cube_map)) {
        ASSERT(face == -1);
    } else {
        ASSERT(face >= 0 && face < 6);
    }
    if (format_entry.block_bytes != 4 || format_entry.compressed()) {
        log_error("Internal error: updateFromMem with unsupported format\n");
        return;
    }
    write_level(pixels, pitch, 4, swap, level, face);
}

void VulkanTexture::set_pixels(RendererContext*, void const* pixels, std::int32_t pitch, std::int32_t level, std::int32_t face) {
    ASSERT(pitch != 0);
    if (format_entry.compressed() || format_entry.depth_stencil() || format_entry.block_bytes == 0) {
        log_error("Internal error: updateFromMem with unsupported format\n");
        return;
    }
    ASSERT(pitch % static_cast<std::int32_t>(std::min(format_entry.block_bytes, 4u)) == 0);
    write_level(pixels, pitch, format_entry.block_bytes, false, level, face);
}

void VulkanTexture::advance_texture_name() {
    if (!streaming) {
        return;
    }
    auto const slot = static_cast<std::size_t>(staging_index);
    std::vector<VkBufferImageCopy> regions;
    for (std::uint32_t level = 0; level < staging_level_offsets.size(); ++level) {
        if ((staging_dirty_levels[slot] & (1u << level)) == 0) {
            continue;
        }
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        level_extent(static_cast<std::int32_t>(level), &width, &height);
        regions.push_back({
            .bufferOffset = staging_level_offsets[level],
            .bufferRowLength = format_entry.row_texels(width),
            .bufferImageHeight = 0,
            .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = level, .baseArrayLayer = 0, .layerCount = 1},
            .imageOffset = {},
            .imageExtent = {.width = width, .height = height, .depth = 1},
        });
    }
    staging_dirty_levels[slot] = 0;
    if (!regions.empty()) {
        staging_buffers[slot].flush(0, VK_WHOLE_SIZE);
        record_update(staging_buffers[slot].get(), regions);
        staging_completion_values[slot] = VulkanRenderer::instance()->pending_completion_value();
    }
    staging_index = (staging_index + 1) % static_cast<std::int32_t>(STAGING_COUNT);
}

void VulkanTexture::unbind_from_texture_units(RendererContext const*) const {}

void VulkanTexture::discard() {
    if (render_target || depth_stencil) {
        image.layout = VK_IMAGE_LAYOUT_UNDEFINED;
    }
}

void* VulkanTexture::native_texture_handle() const {
    return reinterpret_cast<void*>(image.get());
}

std::uint32_t VulkanTexture::texture_name() const {
    return identifier;
}

}
