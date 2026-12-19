#include "engine/vulkan/vulkan_renderer_context.hpp"

#include "engine/bitmap_conversion.hpp"
#include "engine/engine.hpp"
#include "engine/entity_message_get_entity_tex.hpp"
#include "engine/entity_message_get_entity_video_tex.hpp"
#include "engine/flags.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/frame_statistics.hpp"
#include "engine/game_object.hpp"
#include "engine/index_list_cursor.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix_state.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_queue.hpp"
#include "engine/render_queue_instance_iterator.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/shader.hpp"
#include "engine/shader_setup_pass.hpp"
#include "engine/vertex_input_layout.hpp"
#include "engine/vulkan/vulkan_dynamic_draw.hpp"
#include "engine/vulkan/vulkan_frame_buffer.hpp"
#include "engine/vulkan/vulkan_index_buffer.hpp"
#include "engine/vulkan/vulkan_not_implemented.hpp"
#include "engine/vulkan/vulkan_occlusion_query.hpp"
#include "engine/vulkan/vulkan_render_program.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"
#include "engine/vulkan/vulkan_texture.hpp"
#include "engine/vulkan/vulkan_vertex_buffer.hpp"

#include <algorithm>
#include <variant>

namespace engine::vulkan {

bool VulkanRendererContext::PendingClear::any() const {
    return color.has_value() || depth || stencil;
}

bool VulkanRendererContext::RenderTarget::valid() const {
    return has_color() || depth_stencil.valid();
}

bool VulkanRendererContext::RenderTarget::has_color() const {
    return std::ranges::any_of(colors, [](VulkanAttachment const& attachment) { return attachment.valid(); });
}

bool VulkanRendererContext::RenderTarget::has_stencil() const {
    return depth_stencil.valid() && (depth_stencil.aspects & VK_IMAGE_ASPECT_STENCIL_BIT) != 0;
}

bool VulkanRendererContext::get_boolean(RendererContextBoolean type) const {
    if (type == RendererContextBoolean::vertical_sync) {
        return VulkanRenderer::instance()->vertical_sync;
    }
    if (type == RendererContextBoolean::multisampling) {
        return false;
    }
    VulkanNotImplemented::report("RendererContext::get_boolean");
    return false;
}

void VulkanRendererContext::set_boolean(RendererContextBoolean type, bool value) const {
    if (type == RendererContextBoolean::vertical_sync) {
        VulkanRenderer::instance()->set_vertical_sync(value);
        return;
    }
    VulkanNotImplemented::report("RendererContext::set_boolean");
}

VulkanRendererContext::RenderTarget VulkanRendererContext::current_render_target() const {
    RenderTarget render_target;
    if (target == nullptr) {
        auto* const window = VulkanRenderer::instance()->default_frame_buffer();
        if (window == nullptr) {
            return render_target;
        }
        render_target.colors[0] = window->color_attachment();
        render_target.depth_stencil = window->depth_attachment();
        render_target.extent = window->extent;
        return render_target;
    }
    if (!target->views_valid) {
        return render_target;
    }
    render_target.colors = target->colors;
    render_target.depth_stencil = target->depth_stencil;
    render_target.extent = {.width = static_cast<std::uint32_t>(target->width), .height = static_cast<std::uint32_t>(target->height)};
    return render_target;
}

VkCommandBuffer VulkanRendererContext::commands() const {
    return VulkanRenderer::instance()->current_commands();
}

bool VulkanRendererContext::is_rendering() const {
    return rendering;
}

bool VulkanRendererContext::begin_rendering() const {
    if (rendering) {
        return true;
    }
    auto const render_target = current_render_target();
    if (!render_target.valid()) {
        return false;
    }
    auto* const recording = commands();
    if (recording == VK_NULL_HANDLE) {
        return false;
    }
    std::array<VkRenderingAttachmentInfo, 5> color_infos = {};
    std::uint32_t color_count = 0;
    for (std::size_t index = 0; index < render_target.colors.size(); ++index) {
        color_infos[index].sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        auto const& attachment = render_target.colors[index];
        if (!attachment.valid()) {
            continue;
        }
        auto const undefined = attachment.image->layout == VK_IMAGE_LAYOUT_UNDEFINED;
        attachment.image->transition(recording, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, attachment.aspects);
        color_infos[index] = {
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = attachment.view,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = pending_clear.color.has_value() || undefined ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = {.color = pending_clear.color.value_or(VkClearColorValue{})},
        };
        color_count = static_cast<std::uint32_t>(index) + 1;
    }
    VkRenderingAttachmentInfo depth_info = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    VkRenderingAttachmentInfo stencil_info = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    if (render_target.depth_stencil.valid()) {
        auto const& attachment = render_target.depth_stencil;
        auto const undefined = attachment.image->layout == VK_IMAGE_LAYOUT_UNDEFINED;
        attachment.image->transition(recording, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, attachment.aspects);
        depth_info = {
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = attachment.view,
            .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
            .loadOp = pending_clear.depth || undefined ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = {.depthStencil = {.depth = 1.0f, .stencil = 0}},
        };
        stencil_info = depth_info;
        stencil_info.loadOp = pending_clear.stencil || undefined ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
        stencil_info.clearValue = {.depthStencil = {.depth = 1.0f, .stencil = pending_clear.stencil_value}};
    }
    VkRenderingInfo const rendering_info = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {.extent = render_target.extent},
        .layerCount = 1,
        .colorAttachmentCount = color_count,
        .pColorAttachments = color_infos.data(),
        .pDepthAttachment = render_target.depth_stencil.valid() ? &depth_info : nullptr,
        .pStencilAttachment = render_target.has_stencil() ? &stencil_info : nullptr,
    };
    vkCmdBeginRendering(recording, &rendering_info);
    rendering = true;
    rendering_commands = recording;
    pending_clear = {};
    apply_viewport_state();
    apply_rasterizer_state();
    return true;
}

void VulkanRendererContext::end_rendering() const {
    if (!rendering) {
        return;
    }
    auto* const recording = commands();
    if (open_query != nullptr) {
        open_query->close_before_rendering_ends(recording);
        open_query = nullptr;
    }
    vkCmdEndRendering(recording);
    rendering = false;
}

void VulkanRendererContext::finish_rendering() const {
    if (!rendering && pending_clear.any()) {
        begin_rendering();
    }
    pending_clear = {};
    end_rendering();
}

void VulkanRendererContext::clear_active(RenderTarget const& render_target, std::optional<VkClearColorValue> color, bool depth, bool stencil,
                                         std::uint32_t stencil_value) const {
    std::array<VkClearAttachment, 6> attachments = {};
    std::uint32_t count = 0;
    if (color.has_value()) {
        for (std::size_t index = 0; index < render_target.colors.size(); ++index) {
            if (render_target.colors[index].valid()) {
                attachments[count] = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .colorAttachment = static_cast<std::uint32_t>(index), .clearValue = {.color = *color}};
                ++count;
            }
        }
    }
    if (depth || stencil) {
        attachments[count] = {
            .aspectMask = (depth ? VkImageAspectFlags{VK_IMAGE_ASPECT_DEPTH_BIT} : VkImageAspectFlags{0}) |
                          (stencil ? VkImageAspectFlags{VK_IMAGE_ASPECT_STENCIL_BIT} : VkImageAspectFlags{0}),
            .clearValue = {.depthStencil = {.depth = 1.0f, .stencil = stencil_value}},
        };
        ++count;
    }
    VkClearRect const rectangle = {.rect = {.extent = render_target.extent}, .baseArrayLayer = 0, .layerCount = 1};
    vkCmdClearAttachments(commands(), count, attachments.data(), 1, &rectangle);
}

void VulkanRendererContext::clear(ClearBuffer const* buffers, std::uint32_t color, std::int32_t stencil) {
    auto const requested = *buffers;
    auto const render_target = current_render_target();
    std::optional<VkClearColorValue> color_value;
    if (has_flag(requested, ClearBuffer::color) && render_target.has_color()) {
        auto const& linear = BitmapConversion::srgb_to_linear_table();
        color_value = VkClearColorValue{
            .float32 = {linear[color & 0xff], linear[(color >> 8) & 0xff], linear[(color >> 16) & 0xff], static_cast<float>(color >> 24) / 255.0f},
        };
    }
    auto const clear_depth = has_flag(requested, ClearBuffer::depth) && render_target.depth_stencil.valid();
    auto const clear_stencil = has_flag(requested, ClearBuffer::stencil) && render_target.has_stencil();
    if (!color_value.has_value() && !clear_depth && !clear_stencil) {
        return;
    }
    auto const stencil_value = static_cast<std::uint32_t>(stencil);
    if (rendering) {
        clear_active(render_target, color_value, clear_depth, clear_stencil, stencil_value);
        return;
    }
    if (color_value.has_value()) {
        pending_clear.color = color_value;
    }
    if (clear_depth) {
        pending_clear.depth = true;
    }
    if (clear_stencil) {
        pending_clear.stencil = true;
        pending_clear.stencil_value = stencil_value;
    }
}

void VulkanRendererContext::apply_viewport_state() const {
    auto const render_target = current_render_target();
    auto const& rectangle = draw_state.viewport;
    auto* const recording = commands();
    VkViewport const viewport = {
        .x = static_cast<float>(rectangle.x),
        .y = static_cast<float>(rectangle.y),
        .width = static_cast<float>(std::max(rectangle.width, 1)),
        .height = static_cast<float>(std::max(rectangle.height, 1)),
        .minDepth = draw_state.depth_near,
        .maxDepth = draw_state.depth_far,
    };
    auto const left = std::clamp(rectangle.x, 0, static_cast<std::int32_t>(render_target.extent.width));
    auto const top = std::clamp(rectangle.y, 0, static_cast<std::int32_t>(render_target.extent.height));
    auto const right = std::clamp(rectangle.x + rectangle.width, left, static_cast<std::int32_t>(render_target.extent.width));
    auto const bottom = std::clamp(rectangle.y + rectangle.height, top, static_cast<std::int32_t>(render_target.extent.height));
    VkRect2D const scissor = {
        .offset = {.x = left, .y = top},
        .extent = {.width = static_cast<std::uint32_t>(right - left), .height = static_cast<std::uint32_t>(bottom - top)},
    };
    vkCmdSetViewport(recording, 0, 1, &viewport);
    vkCmdSetScissor(recording, 0, 1, &scissor);
}

void VulkanRendererContext::apply_rasterizer_state() const {
    auto* const recording = commands();
    vkCmdSetCullMode(recording, draw_state.culling_enabled ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
    vkCmdSetFrontFace(recording, draw_state.front_face_clockwise ? VK_FRONT_FACE_COUNTER_CLOCKWISE : VK_FRONT_FACE_CLOCKWISE);
    vkCmdSetDepthBiasEnable(recording, draw_state.polygon_offset_enabled ? VK_TRUE : VK_FALSE);
    vkCmdSetDepthBias(recording, draw_state.polygon_offset_units, 0.0f, draw_state.polygon_offset_factor);
}

void VulkanRendererContext::set_viewport(ViewportRectangle const* rectangle) const {
    auto& cache = viewport_cache();
    if (rectangle->x == cache.x && rectangle->y == cache.y && rectangle->width == cache.width && rectangle->height == cache.height) {
        return;
    }
    BackBufferSize size;
    if (!validate_viewport(rectangle, &size)) {
        return;
    }
    cache = *rectangle;
    draw_state.viewport = *rectangle;
    if (rendering) {
        apply_viewport_state();
    }
    store_viewport_state(&size, rectangle);
}

void VulkanRendererContext::set_depth_range(float near_depth, float far_depth) const {
    if (near_depth == draw_state.depth_near && far_depth == draw_state.depth_far) {
        return;
    }
    draw_state.depth_near = near_depth;
    draw_state.depth_far = far_depth;
    if (rendering) {
        apply_viewport_state();
    }
}

void VulkanRendererContext::set_culling(bool enabled) const {
    if (enabled == draw_state.culling_enabled) {
        return;
    }
    draw_state.culling_enabled = enabled;
    if (rendering) {
        vkCmdSetCullMode(commands(), enabled ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
    }
}

void VulkanRendererContext::set_front_face_clockwise(bool clockwise) const {
    if (clockwise == draw_state.front_face_clockwise) {
        return;
    }
    front_face_clockwise() = clockwise;
    draw_state.front_face_clockwise = clockwise;
    if (rendering) {
        vkCmdSetFrontFace(commands(), clockwise ? VK_FRONT_FACE_COUNTER_CLOCKWISE : VK_FRONT_FACE_CLOCKWISE);
    }
}

void VulkanRendererContext::set_polygon_offset(bool enabled, float factor, float units) const {
    pass_polygon_offset = false;
    apply_polygon_offset_state(enabled, factor, units);
}

void VulkanRendererContext::apply_polygon_offset_state(bool enabled, float factor, float units) const {
    draw_state.polygon_offset_enabled = enabled;
    draw_state.polygon_offset_factor = factor;
    draw_state.polygon_offset_units = units;
    if (rendering) {
        auto* const recording = commands();
        vkCmdSetDepthBiasEnable(recording, enabled ? VK_TRUE : VK_FALSE);
        vkCmdSetDepthBias(recording, units, 0.0f, factor);
    }
}

void VulkanRendererContext::set_texture_lod_bias(float bias) const {
    if (draw_state.texture_lod_bias == bias) {
        return;
    }
    draw_state.texture_lod_bias = bias;
    forget_resolved_textures();
}

void VulkanRendererContext::set_texture_filtering(std::int32_t level) const {
    std::int32_t maximum = 1;
    VulkanRenderer::instance()->get_integer(RendererInteger::maximum_anisotropy, &maximum);
    auto const filtering_level = std::min(level, maximum);
    if (draw_state.texture_filtering_level == filtering_level) {
        return;
    }
    draw_state.texture_filtering_level = filtering_level;
    forget_resolved_textures();
}


void VulkanRendererContext::present_to_head_mounted_display(FrameBuffer* frame_buffer, MirrorMode mode, std::int32_t, std::int32_t,
                                                            gui::Rect const& viewport) {
    if (frame_buffer == nullptr) {
        return;
    }
    if (head_mounted_display() != nullptr) {
        VulkanNotImplemented::report("presentToHeadMountedDisplay");
        return;
    }
    auto const source = color_transfer_image(frame_buffer);
    auto const window = color_transfer_image(nullptr);
    if (!source.has_value() || !window.has_value()) {
        return;
    }
    auto const& window_size = back_buffer_size();
    gui::Rect rectangle;
    auto draws_borders = false;
    gui::Size const content = {.width = frame_buffer->width, .height = frame_buffer->height};
    if (mode == MirrorMode::left_eye) {
        rectangle = {.x = 0, .y = 0, .width = window_size.width / 2, .height = window_size.height};
    } else if (mode == MirrorMode::right_eye) {
        rectangle = {.x = window_size.width / 2, .y = 0, .width = window_size.width / 2, .height = window_size.height};
    } else if (mode == MirrorMode::stretched) {
        window_size.fit_viewport(&rectangle, &content, true);
    } else if (!window_size.fit_scaled_viewport(&rectangle, &content)) {
        window_size.fit_viewport(&rectangle, &content, false);
        draws_borders = !(rectangle.y <= 0 && rectangle.x <= 0 && rectangle.x + rectangle.width >= window_size.width &&
                          rectangle.y + rectangle.height >= window_size.height);
    }
    if (source->samples != VK_SAMPLE_COUNT_1_BIT) {
        VulkanNotImplemented::report("mirror of a multisampled frame buffer");
        return;
    }
    if (viewport.width < 1 || viewport.height < 1 || rectangle.width < 1 || rectangle.height < 1) {
        return;
    }
    finish_rendering();
    auto* const recording = commands();
    if (recording == VK_NULL_HANDLE) {
        return;
    }
    source->image->transition(recording, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    window->image->transition(recording, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    if (draws_borders) {
        VkClearColorValue const black = {.float32 = {0.0f, 0.0f, 0.0f, 1.0f}};
        VkImageSubresourceRange const range = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1};
        vkCmdClearColorImage(recording, window->image->get(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &range);
    }
    VkImageSubresourceLayers const layers = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1};
    VkImageBlit const region = {
        .srcSubresource = layers,
        .srcOffsets = {{.x = viewport.x, .y = viewport.y, .z = 0}, {.x = viewport.x + viewport.width, .y = viewport.y + viewport.height, .z = 1}},
        .dstSubresource = layers,
        .dstOffsets = {{.x = rectangle.x, .y = rectangle.y, .z = 0}, {.x = rectangle.x + rectangle.width, .y = rectangle.y + rectangle.height, .z = 1}},
    };
    auto const same_size = viewport.width == rectangle.width && viewport.height == rectangle.height;
    vkCmdBlitImage(recording, source->image->get(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, window->image->get(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                   &region, same_size ? VK_FILTER_NEAREST : VK_FILTER_LINEAR);
    if (target != nullptr) {
        ViewportRectangle const full_window = {.x = 0, .y = 0, .width = window_size.width, .height = window_size.height};
        RenderTargetClear const clear_buffers{};
        set_render_target(nullptr, &full_window, &clear_buffers);
    }
}

void VulkanRendererContext::set_render_target(FrameBuffer* render_target, ViewportRectangle const* rectangle, RenderTargetClear const* clear_buffers) {
    auto* const frame_buffer = static_cast<VulkanFrameBuffer*>(render_target);
    if (frame_buffer != target && (frame_buffer == nullptr || frame_buffer->views_valid)) {
        finish_rendering();
        unbind_render_target_textures(frame_buffer);
        target = frame_buffer;
        auto const usage = frame_buffer != nullptr ? static_cast<FrameBufferUsage>(frame_buffer->attachment_bits) : FrameBufferUsage::none;
        render_target_attachment_bits = with_frame_buffer_usage(render_target_attachment_bits, usage);
    }
    set_viewport(rectangle);
    auto const* const current = get_render_target();
    BackBufferSize const size = current != nullptr ? BackBufferSize{.width = current->width, .height = current->height} : back_buffer_size();
    store_viewport_state(&size, rectangle);
    if (frame_buffer == nullptr) {
        return;
    }
    auto const requested = *clear_buffers;
    if (requested == RenderTargetClear{}) {
        return;
    }
    auto const has_color = frame_buffer->views_valid && std::ranges::any_of(frame_buffer->colors, [](VulkanAttachment const& attachment) {
                               return attachment.valid();
                           });
    auto buffers = ClearBuffer{};
    if (has_flag(requested, RenderTargetClear::color)) {
        if (has_flag(requested, RenderTargetClear::depth_stencil)) {
            buffers = with_flag(ClearBuffer::depth | ClearBuffer::stencil, ClearBuffer::color, has_color);
        } else {
            if (!has_color) {
                return;
            }
            buffers = ClearBuffer::color;
        }
    } else {
        buffers = ClearBuffer::depth | ClearBuffer::stencil;
    }
    clear(&buffers, 0, 0);
}

FrameBuffer* VulkanRendererContext::get_render_target() const {
    return target;
}

void VulkanRendererContext::release_frame_buffer(VulkanFrameBuffer const* frame_buffer) {
    if (target != frame_buffer) {
        return;
    }
    auto const size = back_buffer_size();
    ViewportRectangle const rectangle = {.x = 0, .y = 0, .width = size.width, .height = size.height};
    RenderTargetClear const clear_buffers{};
    set_render_target(nullptr, &rectangle, &clear_buffers);
}

void VulkanRendererContext::window_image_changed() {
    rendering = false;
    pending_clear = {};
    if (open_query != nullptr) {
        open_query->query_open = false;
        open_query = nullptr;
    }
}

std::optional<VulkanRendererContext::TransferImage> VulkanRendererContext::color_transfer_image(FrameBuffer const* frame_buffer) const {
    if (frame_buffer == nullptr) {
        auto* const window = VulkanRenderer::instance()->default_frame_buffer();
        if (window == nullptr) {
            return std::nullopt;
        }
        return TransferImage{.image = &window->color, .format = VulkanDefaultFrameBuffer::COLOR_FORMAT, .extent = window->extent};
    }
    auto const& attachment = static_cast<VulkanFrameBuffer const*>(frame_buffer)->colors[0];
    if (!attachment.valid()) {
        return std::nullopt;
    }
    return TransferImage{
        .image = attachment.image,
        .format = attachment.format,
        .extent = {.width = attachment.image->extent.width, .height = attachment.image->extent.height},
        .samples = attachment.samples,
    };
}

void VulkanRendererContext::copy_region(TransferImage const& source, std::int32_t source_x, std::int32_t source_y, TransferImage const& destination,
                                        std::uint32_t destination_level, std::uint32_t destination_layer, std::int32_t destination_x,
                                        std::int32_t destination_y, std::int32_t width, std::int32_t height) const {
    if (source.image == destination.image) {
        log_warning("Vulkan: copy of an image onto itself is not supported\n");
        return;
    }
    finish_rendering();
    auto* const recording = commands();
    if (recording == VK_NULL_HANDLE) {
        return;
    }
    auto const source_samples_multiple = source.samples != VK_SAMPLE_COUNT_1_BIT;
    auto const same_format = source.format == destination.format;
    if (destination.samples != VK_SAMPLE_COUNT_1_BIT || (source_samples_multiple && !same_format)) {
        VulkanNotImplemented::report("copy between multisampled images of different layout");
        return;
    }
    source.image->transition(recording, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    destination.image->transition(recording, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    VkImageSubresourceLayers const source_layers = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1};
    VkImageSubresourceLayers const destination_layers = {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .mipLevel = destination_level,
        .baseArrayLayer = destination_layer,
        .layerCount = 1,
    };
    VkOffset3D const source_offset = {.x = source_x, .y = source_y, .z = 0};
    VkOffset3D const destination_offset = {.x = destination_x, .y = destination_y, .z = 0};
    VkExtent3D const extent = {.width = static_cast<std::uint32_t>(width), .height = static_cast<std::uint32_t>(height), .depth = 1};
    if (source_samples_multiple) {
        VkImageResolve const region = {
            .srcSubresource = source_layers,
            .srcOffset = source_offset,
            .dstSubresource = destination_layers,
            .dstOffset = destination_offset,
            .extent = extent,
        };
        vkCmdResolveImage(recording, source.image->get(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination.image->get(),
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        return;
    }
    if (same_format) {
        VkImageCopy const region = {
            .srcSubresource = source_layers,
            .srcOffset = source_offset,
            .dstSubresource = destination_layers,
            .dstOffset = destination_offset,
            .extent = extent,
        };
        vkCmdCopyImage(recording, source.image->get(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination.image->get(),
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        return;
    }
    VkImageBlit const region = {
        .srcSubresource = source_layers,
        .srcOffsets = {source_offset, {.x = source_x + width, .y = source_y + height, .z = 1}},
        .dstSubresource = destination_layers,
        .dstOffsets = {destination_offset, {.x = destination_x + width, .y = destination_y + height, .z = 1}},
    };
    vkCmdBlitImage(recording, source.image->get(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination.image->get(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                   &region, VK_FILTER_NEAREST);
}

void VulkanRendererContext::copy_frame_buffer_to_texture(FrameBuffer const* source_frame_buffer, ViewportRectangle const* rectangle, std::int32_t x_offset,
                                                         std::int32_t y_offset, Texture const* target_texture, std::int32_t level,
                                                         std::uint32_t cube_face) const {
    auto const& texture = static_cast<VulkanTexture const&>(*target_texture);
    if (!has_flag(texture.flags, TextureFlag::render_target)) {
        log_error("Vulkan: copyFrameBufferToTexture: tex is not rendertarget\n");
        return;
    }
    if (rectangle->x < 0 || rectangle->y < 0 || rectangle->width < 0 || (y_offset | x_offset | rectangle->height) < 0) {
        log_error("Internal error: invalid copy rect parameters: %d %d %d %d %d %d\n", rectangle->x, rectangle->y, rectangle->width, rectangle->height,
                  x_offset, y_offset);
        return;
    }
    if (rectangle->width == 0 || rectangle->height < 1) {
        return;
    }
    auto const source = color_transfer_image(source_frame_buffer);
    if (!source.has_value()) {
        return;
    }
    if (rectangle->x + rectangle->width > static_cast<std::int32_t>(source->extent.width) ||
        rectangle->y + rectangle->height > static_cast<std::int32_t>(source->extent.height)) {
        log_error("Internal error: invalid source rect\n");
        return;
    }
    if (rectangle->width + x_offset > texture.size.width || rectangle->height + y_offset > texture.size.height) {
        log_error("Internal error: source rect does not match with texture size\n");
        return;
    }
    if (texture.cube && cube_face >= 6) {
        log_error("Internal error: invalid cube side index\n");
        cube_face = 0;
    }
    std::uint32_t level_width = 0;
    std::uint32_t level_height = 0;
    texture.level_extent(level, &level_width, &level_height);
    TransferImage const destination = {
        .image = &texture.image,
        .format = texture.format_entry.format,
        .extent = {.width = level_width, .height = level_height},
        .samples = texture.samples,
    };
    copy_region(*source, rectangle->x, rectangle->y, destination, static_cast<std::uint32_t>(level), texture.cube ? cube_face : 0, x_offset, y_offset,
                rectangle->width, rectangle->height);
}

void VulkanRendererContext::blit(FrameBuffer* source_frame_buffer, FrameBuffer* target_frame_buffer, std::array<std::int32_t, 2> const* position,
                                 std::array<std::int32_t, 2> const* size, std::array<std::int32_t, 2> const* destination) {
    auto const source = color_transfer_image(source_frame_buffer);
    auto const target_image = color_transfer_image(target_frame_buffer);
    if (!source.has_value() || !target_image.has_value()) {
        return;
    }
    auto const source_row = static_cast<std::int32_t>(source->extent.height) - (*position)[1] - (*size)[1];
    auto const destination_row = static_cast<std::int32_t>(target_image->extent.height) - (*destination)[1] - (*size)[1];
    if ((*position)[0] < 0 || source_row < 0 || (*size)[0] < 0 || (*size)[1] < 0 || (*position)[0] + (*size)[0] > static_cast<std::int32_t>(source->extent.width) ||
        (*destination)[0] < 0 || destination_row < 0 || (*destination)[0] + (*size)[0] > static_cast<std::int32_t>(target_image->extent.width)) {
        log_warning("Invalid blit rect (sx=%d sy=%d w=%d h=%d sdw=%d sdh=%d dx=%d dy=%d ddw=%d ddh=%d)\n", (*position)[0], (*position)[1], (*size)[0],
                    (*size)[1], static_cast<int>(source->extent.width), static_cast<int>(source->extent.height), (*destination)[0], (*destination)[1],
                    static_cast<int>(target_image->extent.width), static_cast<int>(target_image->extent.height));
        return;
    }
    if ((*size)[0] == 0 || (*size)[1] == 0) {
        return;
    }
    copy_region(*source, (*position)[0], source_row, *target_image, 0, 0, (*destination)[0], destination_row, (*size)[0], (*size)[1]);
}

void VulkanRendererContext::prepare_texture_for_sampling(VulkanTexture const& texture) const {
    if (texture.image.layout == texture.sampled_layout) {
        return;
    }
    finish_rendering();
    auto* const recording = commands();
    if (recording != VK_NULL_HANDLE) {
        texture.image.transition(recording, texture.sampled_layout, texture.format_entry.aspects);
    }
}

void VulkanRendererContext::finish_frame() const {}

void VulkanRendererContext::flush_commands() {
    finish_rendering();
    VulkanRenderer::instance()->flush_commands();
}

void VulkanRendererContext::lock() {
    mutex.lock();
    ++lock_count;
}

void VulkanRendererContext::unlock() {
    --lock_count;
    mutex.unlock();
}

}

namespace engine::vulkan {

void VulkanRendererContext::reset_bindings() const {
    bound = {};
    uniform_state.invalidate();
    generated_indices = {};
    forget_resolved_textures();
}

void VulkanRendererContext::forget_resolved_textures() const {
    resolved_units = {};
    texture_units_changed = true;
}

void VulkanRendererContext::apply_pass_command(DisableDepthWritesCommand const&) const {
    pass_state.depth_writes = false;
}

void VulkanRendererContext::apply_pass_command(StencilCommand const& command) const {
    pass_state.stencil = command;
}

void VulkanRendererContext::apply_pass_command(PolygonOffsetCommand const&) const {
    if (frame_buffer_usage(render_target_attachment_bits) == FrameBufferUsage::shadow_map) {
        return;
    }
    pass_state.polygon_offset = true;
}

void VulkanRendererContext::apply_pass_command(DisableCullingCommand const&) const {
    pass_state.culling = false;
}

void VulkanRendererContext::apply_pass_command(LightCommand const& command) const {
    uniform_state.apply_light(command);
}

void VulkanRendererContext::apply_pass_command(SunLightCommand const& command) const {
    uniform_state.apply_sun_light(command);
}

void VulkanRendererContext::apply_pass_command(TextureCommand const& command) const {
    bind_texture(command.unit, command.texture, command.with_sampler);
}

void VulkanRendererContext::apply_pass_command(TextureSlotCommand const& command) const {
    if (command.slot >= GLOBAL_TEXTURE_COUNT) {
        return;
    }
    auto const& texture = RendererLightState::instance().global_textures[command.slot];
    if (texture == nullptr) {
        return;
    }
    bind_texture(command.unit, texture.get(), command.with_sampler);
}

void VulkanRendererContext::bind_texture(std::uint32_t unit, Texture const* texture, bool with_sampler) const {
    if (unit >= TEXTURE_UNIT_COUNT) {
        return;
    }
    auto& binding = texture_units[unit];
    auto const* const vulkan_texture = static_cast<VulkanTexture const*>(texture);
    if (binding.texture == vulkan_texture && binding.own_sampler == with_sampler) {
        return;
    }
    binding = {.texture = vulkan_texture, .own_sampler = with_sampler};
    texture_units_changed = true;
}

void VulkanRendererContext::apply_queue_commands(std::vector<QueueCommand> const& queue_commands, RenderQueue const* queue, GameObject const* object) const {
    for (auto const& command : queue_commands) {
        std::visit([&](auto const& typed) { apply_queue_command(typed, queue, object); }, command);
    }
}

void VulkanRendererContext::apply_queue_command(EntityParametersCommand const& command, RenderQueue const* queue, GameObject const*) const {
    uniform_state.write_entity_parameters(command, queue);
}

void VulkanRendererContext::apply_queue_command(FadeCommand const& command, RenderQueue const* queue, GameObject const*) const {
    uniform_state.write_fade(command, queue);
}

void VulkanRendererContext::apply_queue_command(EntityTextureCommand const& command, RenderQueue const*, GameObject const* object) const {
    if (object == nullptr) {
        return;
    }
    EntityMessageGetEntityTex message{GameObjectMessageType::texture, command.value, command.flags};
    const_cast<GameObject*>(object)->handle_message(&message);
    if (auto const* texture = message.texture.get(); texture != nullptr) {
        bind_texture(command.unit, texture, command.with_sampler);
    }
}

void VulkanRendererContext::apply_queue_command(AnimatedTextureCommand const& command, RenderQueue const*, GameObject const* object) const {
    auto const count = static_cast<std::uint32_t>(command.textures.size());
    if (count == 0) {
        return;
    }
    auto const selected = object != nullptr ? object->animation_frame() : 0;
    std::uint32_t frame = 0;
    if (selected != 0) {
        frame = selected - 1 < count ? selected - 1 : (selected - 1) % count;
    } else {
        frame = static_cast<std::uint32_t>(shader_time * command.frequency) % count;
    }
    bind_texture(command.unit, command.textures[frame], command.with_sampler);
}

void VulkanRendererContext::apply_queue_command(EntityVideoTextureCommand const& command, RenderQueue const*, GameObject const* object) const {
    if (object == nullptr) {
        return;
    }
    EntityMessageGetEntityVideoTex message{GameObjectMessageType::slot_texture, command.value};
    const_cast<GameObject*>(object)->handle_message(&message);
    if (auto const* texture = message.first_texture.get(); texture != nullptr) {
        bind_texture(command.unit, texture, command.with_sampler);
    }
    if (auto const* texture = message.second_texture.get(); texture != nullptr) {
        bind_texture(command.unit + 1, texture, command.with_sampler);
    }
}

void VulkanRendererContext::apply_queue_command(ObjectTextureCommand const& command, RenderQueue const*, GameObject const* object) const {
    if (object == nullptr || object->object_texture == nullptr) {
        return;
    }
    bind_texture(command.unit, object->object_texture.get(), command.with_sampler);
}

void VulkanRendererContext::apply_pass_render_state() const {
    set_culling(pass_state.culling);
    if (pass_state.polygon_offset && !pass_polygon_offset) {
        apply_polygon_offset_state(true, -1.0f, -2.0f);
        pass_polygon_offset = true;
    } else if (!pass_state.polygon_offset && pass_polygon_offset) {
        apply_polygon_offset_state(false, draw_state.polygon_offset_factor, draw_state.polygon_offset_units);
        pass_polygon_offset = false;
    }
}

void VulkanRendererContext::build_pipeline_key() const {
    auto const& program = *current_program;
    auto const render_target = current_render_target();
    VulkanPipelineKey key = {
        .vertex_shader = program.vertex_shader->proxy->identifier,
        .fragment_shader = program.fragment_shader->proxy->identifier,
        .input_layout = program.input_layout,
        .source_blend = program.blend_enabled ? program.source_blend : VK_BLEND_FACTOR_ONE,
        .destination_blend = program.blend_enabled ? program.destination_blend : VK_BLEND_FACTOR_ZERO,
        .blend_enabled = program.blend_enabled,
        .alpha_to_coverage = program.alpha_to_coverage,
    };
    std::uint32_t color_count = 0;
    for (std::size_t index = 0; index < VulkanPipelineKey::MAXIMUM_COLOR_ATTACHMENTS; ++index) {
        auto const& attachment = render_target.colors[index];
        if (!attachment.valid()) {
            continue;
        }
        key.color_formats[index] = attachment.format;
        key.samples = attachment.samples;
        color_count = static_cast<std::uint32_t>(index) + 1;
    }
    key.color_attachment_count = static_cast<std::uint8_t>(color_count);
    for (std::uint32_t index = 0; index < color_count; ++index) {
        auto const mask = index < program.color_attachment_count ? (program.color_write_masks >> (index * 4)) & 0xf : 0xfu;
        key.color_write_masks |= mask << (index * 4);
    }
    if (render_target.depth_stencil.valid()) {
        key.depth_format = render_target.depth_stencil.format;
        key.samples = render_target.depth_stencil.samples;
        if (render_target.has_stencil()) {
            key.stencil_format = render_target.depth_stencil.format;
        }
    }
    pipeline_key = key;
    pipeline_key_changed = true;
}

void VulkanRendererContext::build_pass_depth_stencil() const {
    depth_stencil_pending = true;
    pass_depth_stencil = {.depth_write = pass_state.depth_writes, .depth_compare = current_program->depth_compare};
    if (!pass_state.stencil.has_value()) {
        return;
    }
    auto const& stencil = *pass_state.stencil;
    pass_depth_stencil.stencil = true;
    pass_depth_stencil.stencil_compare = static_cast<VkCompareOp>(stencil.function);
    pass_depth_stencil.fail = static_cast<VkStencilOp>(stencil.fail);
    pass_depth_stencil.depth_fail = static_cast<VkStencilOp>(stencil.depth_fail);
    pass_depth_stencil.pass = static_cast<VkStencilOp>(stencil.depth_pass);
    pass_depth_stencil.compare_mask = static_cast<std::uint32_t>(stencil.mask) & 0xff;
    pass_depth_stencil.reference = static_cast<std::uint32_t>(stencil.reference) & 0xff;
}

void VulkanRendererContext::write_object_constants(GameObject const* object) const {
    auto const& program = *current_program;
    if (program.object_matrix_request != MatrixStateBit{}) {
        auto request = program.object_matrix_request;
        update_matrix_state(request);
    }
    auto fade = 1.0f;
    if (!instanced_drawing) {
        fade = object != nullptr ? object->sky_light_factor : default_sky_light_factor();
    }
    for (auto const& stage : program.stages) {
        uniform_state.write_group(stage.object_uniforms, object, fade);
    }
}

VkDescriptorImageInfo VulkanRendererContext::texture_image(std::uint32_t unit, VulkanTextureKind kind) const {
    auto* const renderer = VulkanRenderer::instance();
    auto const& binding = texture_units[unit];
    auto const* const texture = binding.texture;
    auto compatible = texture != nullptr && texture->sampled_view.get() != VK_NULL_HANDLE;
    if (compatible) {
        switch (kind) {
        case VulkanTextureKind::cube:
            compatible = texture->cube;
            break;
        case VulkanTextureKind::shadow:
            compatible = texture->depth_stencil && !texture->cube;
            break;
        case VulkanTextureKind::multisampled:
            compatible = texture->samples != VK_SAMPLE_COUNT_1_BIT;
            break;
        default:
            compatible = !texture->cube && texture->samples == VK_SAMPLE_COUNT_1_BIT;
            break;
        }
    }
    auto& resolved = resolved_units[unit];
    if (!compatible) {
        VulkanSamplerParameters const parameters = {.compare = kind == VulkanTextureKind::shadow, .base_level_only = true};
        if (resolved.texture_identifier != 0 || resolved.kind != kind || resolved.parameters != parameters) {
            auto const& fallback = renderer->fallback_textures.fallback(kind);
            resolved = {
                .kind = kind,
                .parameters = parameters,
                .image =
                    {
                        .sampler = renderer->sampler_cache.obtain(parameters, draw_state.texture_filtering_level, draw_state.texture_lod_bias),
                        .imageView = fallback.view.get(),
                        .imageLayout = fallback.layout,
                    },
            };
        }
        return resolved.image;
    }
    auto parameters = texture->sampler_parameters;
    if (!binding.own_sampler) {
        if (auto const* const override_parameters = current_program->sampler_override(unit); override_parameters != nullptr) {
            parameters = *override_parameters;
        }
    }
    parameters.compare = kind == VulkanTextureKind::shadow;
    prepare_texture_for_sampling(*texture);
    if (resolved.texture_identifier != texture->identifier || resolved.kind != kind || resolved.parameters != parameters) {
        resolved = {
            .texture_identifier = texture->identifier,
            .kind = kind,
            .parameters = parameters,
            .image =
                {
                    .sampler = renderer->sampler_cache.obtain(parameters, draw_state.texture_filtering_level, draw_state.texture_lod_bias),
                    .imageView = texture->sampled_view.get(),
                    .imageLayout = texture->sampled_layout,
                },
        };
    }
    return resolved.image;
}

void VulkanRendererContext::resolve_texture_images() const {
    auto const& program = *current_program;
    unit_image_mask = 0;
    sampled_texture_count = 0;
    for (std::uint32_t unit = 0; unit < TEXTURE_UNIT_COUNT; ++unit) {
        auto const kind = program.texture_kinds[unit];
        if (kind == VulkanTextureKind::none) {
            continue;
        }
        unit_images[unit] = texture_image(unit, kind);
        unit_image_mask |= 1u << unit;
        if (resolved_units[unit].texture_identifier != 0) {
            sampled_textures[sampled_texture_count] = texture_units[unit].texture;
            ++sampled_texture_count;
        }
    }
    texture_units_changed = false;
    unit_images_pending = true;
}

void VulkanRendererContext::prepare_resolved_textures() const {
    for (std::size_t index = 0; index < sampled_texture_count; ++index) {
        prepare_texture_for_sampling(*sampled_textures[index]);
    }
}

void VulkanRendererContext::synchronize_command_buffer(VkCommandBuffer recording) const {
    if (bound.commands == recording) {
        return;
    }
    bound = {};
    bound.commands = recording;
    pipeline_key_changed = true;
    depth_stencil_pending = true;
    uniform_state.invalidate();
}

VulkanTopologyClass VulkanRendererContext::topology_class(VkPrimitiveTopology topology) {
    switch (topology) {
    case VK_PRIMITIVE_TOPOLOGY_LINE_LIST:
    case VK_PRIMITIVE_TOPOLOGY_LINE_STRIP:
        return VulkanTopologyClass::lines;
    case VK_PRIMITIVE_TOPOLOGY_POINT_LIST:
        return VulkanTopologyClass::points;
    default:
        return VulkanTopologyClass::triangles;
    }
}

bool VulkanRendererContext::begin_draw(VkPrimitiveTopology topology, std::uint32_t input_layout) const {
    auto const& program = *current_program;
    auto* const renderer = VulkanRenderer::instance();
    if (texture_units_changed) {
        resolve_texture_images();
    } else {
        prepare_resolved_textures();
    }
    auto const& images = unit_images;
    auto const image_mask = unit_image_mask;
    if (!begin_rendering()) {
        return false;
    }
    auto* const recording = rendering_commands;
    synchronize_command_buffer(recording);
    auto const topology_kind = topology_class(topology);
    if (pipeline_key_changed || pipeline_key.input_layout != input_layout || pipeline_key.topology_class != topology_kind) {
        pipeline_key.input_layout = input_layout;
        pipeline_key.topology_class = topology_kind;
        if (!bound.pipeline_key.has_value() || *bound.pipeline_key != pipeline_key) {
            auto const vertex_module = program.vertex_shader->proxy->acquire();
            auto const fragment_module = program.fragment_shader->proxy->acquire();
            if (vertex_module == VK_NULL_HANDLE || fragment_module == VK_NULL_HANDLE) {
                return false;
            }
            auto const pipeline = renderer->pipeline_cache.obtain(pipeline_key, vertex_module, fragment_module,
                                                                  renderer->input_layout_cache.layout(input_layout), program.vertex_shader->attribute_mask);
            if (pipeline == VK_NULL_HANDLE) {
                return false;
            }
            bound.pipeline_key = pipeline_key;
            if (pipeline != bound.pipeline) {
                vkCmdBindPipeline(recording, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
                bound.pipeline = pipeline;
                ++program_switch_count;
            }
        }
        pipeline_key_changed = false;
    }
    if (bound.topology != topology) {
        vkCmdSetPrimitiveTopology(recording, topology);
        bound.topology = topology;
    }
    auto const& depth_stencil = pass_depth_stencil;
    if (depth_stencil_pending && (!bound.depth_stencil.has_value() || *bound.depth_stencil != depth_stencil)) {
        vkCmdSetDepthTestEnable(recording, VK_TRUE);
        vkCmdSetDepthWriteEnable(recording, depth_stencil.depth_write ? VK_TRUE : VK_FALSE);
        vkCmdSetDepthCompareOp(recording, depth_stencil.depth_compare);
        vkCmdSetStencilTestEnable(recording, depth_stencil.stencil ? VK_TRUE : VK_FALSE);
        vkCmdSetStencilOp(recording, VK_STENCIL_FACE_FRONT_AND_BACK, depth_stencil.fail, depth_stencil.pass, depth_stencil.depth_fail,
                          depth_stencil.stencil_compare);
        vkCmdSetStencilCompareMask(recording, VK_STENCIL_FACE_FRONT_AND_BACK, depth_stencil.compare_mask);
        vkCmdSetStencilWriteMask(recording, VK_STENCIL_FACE_FRONT_AND_BACK, 0xff);
        vkCmdSetStencilReference(recording, VK_STENCIL_FACE_FRONT_AND_BACK, depth_stencil.reference);
        bound.depth_stencil = depth_stencil;
    }
    depth_stencil_pending = false;
    if (!uniform_state.upload(renderer->frame_ring, program) || uniform_state.descriptor_set == VK_NULL_HANDLE) {
        return false;
    }
    if (bound.uniform_set != uniform_state.descriptor_set || bound.uniform_offsets != uniform_state.offsets) {
        vkCmdBindDescriptorSets(recording, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer->pipeline_cache.layout(), 0, 1, &uniform_state.descriptor_set,
                                static_cast<std::uint32_t>(uniform_state.offsets.size()), uniform_state.offsets.data());
        bound.uniform_set = uniform_state.descriptor_set;
        bound.uniform_offsets = uniform_state.offsets;
    }
    uniform_state.push_environment_bases(recording, renderer->pipeline_cache.layout(), program, instanced_drawing);
    if (!unit_images_pending && (image_mask & ~bound.image_mask) == 0) {
        return true;
    }
    unit_images_pending = false;
    std::array<VkWriteDescriptorSet, TEXTURE_UNIT_COUNT> writes;
    std::uint32_t count = 0;
    for (std::uint32_t unit = 0; unit < TEXTURE_UNIT_COUNT; ++unit) {
        auto const unit_bit = 1u << unit;
        if ((image_mask & unit_bit) == 0) {
            continue;
        }
        auto const& current = images[unit];
        auto& pushed = bound.images[unit];
        if ((bound.image_mask & unit_bit) != 0 && current.sampler == pushed.sampler && current.imageView == pushed.imageView &&
            current.imageLayout == pushed.imageLayout) {
            continue;
        }
        pushed = current;
        writes[count] = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstBinding = unit,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .pImageInfo = &pushed,
        };
        ++count;
    }
    bound.image_mask |= image_mask;
    if (count != 0) {
        vkCmdPushDescriptorSetKHR(recording, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer->pipeline_cache.layout(), 1, count, writes.data());
        texture_bind_count += count;
    }
    return true;
}

void VulkanRendererContext::bind_vertex_sources(VkCommandBuffer recording) const {
    std::array const sources = {vertex_source, instance_source};
    auto const slots = instanced_drawing ? std::size_t{2} : std::size_t{1};
    for (std::size_t slot = 0; slot < slots; ++slot) {
        auto const& source = sources[slot];
        if (source.buffer == VK_NULL_HANDLE || bound.vertex_sources[slot] == source) {
            continue;
        }
        vkCmdBindVertexBuffers2(recording, static_cast<std::uint32_t>(slot), 1, &source.buffer, &source.offset, nullptr, &source.stride);
        bound.vertex_sources[slot] = source;
        ++array_buffer_bind_count;
    }
}

void VulkanRendererContext::bind_index_buffer(VkBuffer buffer, VkDeviceSize offset) const {
    if (bound.index_buffer == buffer && bound.index_offset == offset) {
        return;
    }
    vkCmdBindIndexBuffer(bound.commands, buffer, offset, VK_INDEX_TYPE_UINT16);
    bound.index_buffer = buffer;
    bound.index_offset = offset;
    ++element_buffer_bind_count;
}

void VulkanRendererContext::draw_indexed(std::uint32_t count, std::uint32_t first, std::int32_t base_vertex) const {
    auto* const recording = bound.commands;
    bind_vertex_sources(recording);
    vkCmdDrawIndexed(recording, count, instanced_drawing ? instance_count : 1u, first, base_vertex, instanced_drawing ? 0u : uniform_state.environment_bases());
    ++draw_call_count;
}

std::uint64_t VulkanRendererContext::draw_index_lists(RenderQueue const* queue, std::int32_t base_vertex) const {
    std::uint64_t total = 0;
    for (auto const* list = queue->index_lists.data(); list != queue->index_lists_end; ++list) {
        total += list->count;
    }
    if (total <= 2) {
        return 0;
    }
    drawn_index_count += total;
    auto& ring = VulkanRenderer::instance()->frame_ring;
    auto remaining = total / 3;
    IndexListCursor cursor;
    while (remaining != 0) {
        auto const triangles = std::min<std::uint64_t>(remaining, ring.maximum_allocation() / (3 * sizeof(std::uint16_t)));
        auto const allocation = ring.allocate(triangles * 3 * sizeof(std::uint16_t));
        if (!allocation.has_value()) {
            break;
        }
        queue->copy_index_lists(&cursor, triangles * 3, allocation->data);
        if (!begin_draw(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, current_program->input_layout)) {
            break;
        }
        bind_index_buffer(allocation->buffer, allocation->offset);
        draw_indexed(static_cast<std::uint32_t>(triangles * 3), 0, base_vertex);
        remaining -= triangles;
    }
    return instanced_drawing ? std::uint64_t{instance_count} * total : total;
}

std::uint64_t VulkanRendererContext::draw_generated_indices(RenderQueue const* queue, std::int32_t base_vertex) const {
    auto first = queue->generated_first;
    auto const end = queue->generated_end;
    if (end <= first) {
        return 0;
    }
    auto& ring = VulkanRenderer::instance()->frame_ring;
    auto remaining = end - first;
    auto const drawn = instanced_drawing ? std::uint64_t{instance_count} * remaining : remaining;
    do {
        auto const stale = generated_indices.buffer == VK_NULL_HANDLE || generated_indices.frame_serial != ring.frame_serial();
        if (stale || first < generated_index_first() || generated_index_end() < first + 3) {
            auto const allocation = ring.allocate(GENERATED_INDEX_BYTES);
            if (!allocation.has_value()) {
                break;
            }
            generate_transparent_face_indices(first, GENERATED_INDEX_COUNT, reinterpret_cast<std::uint16_t*>(allocation->data));
            generated_indices = {.buffer = allocation->buffer, .offset = allocation->offset, .frame_serial = ring.frame_serial()};
            drawn_index_count += generated_index_end() - first;
        }
        auto const count = std::min(remaining, generated_index_end() - first);
        if (count == 0 || !begin_draw(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, current_program->input_layout)) {
            break;
        }
        bind_index_buffer(generated_indices.buffer, generated_indices.offset);
        draw_indexed(static_cast<std::uint32_t>(count), static_cast<std::uint32_t>(first - generated_index_first()), base_vertex);
        first += count;
        remaining -= count;
    } while (remaining != 0);
    return drawn;
}

std::uint64_t VulkanRendererContext::draw_index_ranges(RenderQueue const* queue, std::int32_t base_vertex) const {
    std::uint64_t drawn = 0;
    for (auto const* range = queue->index_ranges.data(); range != queue->index_ranges_end; ++range) {
        auto const count = std::uint64_t{range->count};
        if (count <= 2) {
            continue;
        }
        auto* const index_buffer = static_cast<VulkanIndexBuffer*>(range->buffer);
        index_buffer->upload_if_pending();
        if (!index_buffer->buffer.valid()) {
            continue;
        }
        if (!begin_draw(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, current_program->input_layout)) {
            break;
        }
        drawn += instanced_drawing ? std::uint64_t{instance_count} * count : count;
        bind_index_buffer(index_buffer->buffer.get(), 0);
        draw_indexed(static_cast<std::uint32_t>(count), range->first, base_vertex);
    }
    return drawn;
}

std::uint64_t VulkanRendererContext::draw_strips(RenderQueue const* queue, std::int32_t base_vertex) const {
    std::uint64_t drawn = 0;
    for (std::uint64_t index = 0; index < queue->strip_count; ++index) {
        auto const& strip = queue->strips[index];
        if (strip.count <= 2) {
            continue;
        }
        auto* const index_buffer = static_cast<VulkanIndexBuffer*>(strip.buffer);
        index_buffer->upload_if_pending();
        if (!index_buffer->buffer.valid()) {
            continue;
        }
        if (!begin_draw(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP, current_program->input_layout)) {
            break;
        }
        auto const triangles = std::uint64_t{strip.count} - 2;
        drawn += (instanced_drawing ? std::uint64_t{instance_count} * triangles : triangles) * 3;
        bind_index_buffer(index_buffer->buffer.get(), 0);
        draw_indexed(strip.count, strip.first, base_vertex);
    }
    return drawn;
}

std::uint64_t VulkanRendererContext::draw_render_queue(RenderQueue const* queue) const {
    auto const* const layout = queue->layout;
    auto* const vertex_buffer = static_cast<VulkanVertexBuffer*>(layout->vertex_buffer.get());
    vertex_buffer->upload();
    if (!vertex_buffer->buffer.valid()) {
        return 0;
    }
    vertex_source = {.buffer = vertex_buffer->buffer.get(), .offset = 0, .stride = vertex_buffer->stride};
    auto const base_vertex = static_cast<std::int32_t>(layout->base_vertex);
    auto drawn = draw_index_lists(queue, base_vertex);
    drawn += draw_generated_indices(queue, base_vertex);
    drawn += draw_index_ranges(queue, base_vertex);
    return drawn + draw_strips(queue, base_vertex);
}

std::uint64_t VulkanRendererContext::draw_moveable_queues(Shader const* shader, ShaderSetupPass const* pass) const {
    std::uint64_t drawn = 0;
    MatrixState::current() = &MatrixState::object();
    for (auto const* queue = shader->first_moveable_queue; queue != nullptr; queue = queue->next_within_state) {
        for (auto const& block : queue->entity_blocks) {
            for (std::uint64_t index = 0; index < block->count; ++index) {
                auto const* const object = block->entities[index];
                MatrixState::object().camera_relative = has_flag(object->flags, GameObjectFlag::uniform_scale);
                MatrixState::object().valid_bits = {};
                convert_to_matrix4x4<float, float>(object->world, MatrixState::object().model);
                write_object_constants(object);
                apply_queue_commands(pass->commands.queue_commands, queue, object);
                drawn += draw_render_queue(queue);
            }
        }
    }
    MatrixState::current() = &SceneMatrixState::instance().matrices;
    return drawn;
}

std::uint64_t VulkanRendererContext::draw_instanced_queues(Shader const* shader, ShaderSetupPass const* pass) const {
    auto& ring = VulkanRenderer::instance()->frame_ring;
    std::uint64_t drawn = 0;
    for (auto const* queue = shader->first_moveable_queue; queue != nullptr; queue = queue->next_within_state) {
        auto remaining = queue->entity_count;
        if (remaining == 0) {
            continue;
        }
        auto const* const first = queue->entity_blocks.front()->entities[0];
        write_object_constants(first);
        apply_queue_commands(pass->commands.queue_commands, queue, first);
        RenderQueueInstanceIterator iterator(*queue);
        do {
            auto const count = std::min<std::uint64_t>(remaining, INSTANCES_PER_BATCH);
            auto const allocation = ring.allocate(count * VulkanInputLayout::INSTANCE_STRIDE);
            if (!allocation.has_value()) {
                break;
            }
            iterator.fill_instance_attributes(shader->setup.flags, allocation->data, count);
            instance_source = {.buffer = allocation->buffer, .offset = allocation->offset, .stride = VulkanInputLayout::INSTANCE_STRIDE};
            instance_count = static_cast<std::uint32_t>(count);
            drawn += draw_render_queue(queue);
            remaining -= count;
        } while (remaining != 0);
    }
    return drawn;
}

std::uint64_t VulkanRendererContext::draw_dynamic(VulkanDynamicDraw& current_dynamic_draw, std::shared_ptr<VertexBufferBindSetup> const& bind_setup) const {
    auto const input_layout = current_dynamic_draw.input_layout_for(bind_setup);
    if (!input_layout.has_value()) {
        return 0;
    }
    auto const& block = current_dynamic_draw.block;
    vertex_source = {.buffer = block.buffer, .offset = block.offset + current_dynamic_draw.write_offset, .stride = static_cast<VkDeviceSize>(current_dynamic_draw.vertex_size)};
    auto const primitives = std::uint64_t{current_dynamic_draw.primitive_count};
    auto topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    auto index_buffer = current_dynamic_draw.sequential_index_buffer.get();
    std::uint64_t count = 0;
    switch (current_dynamic_draw.primitive_type) {
    case DynamicPrimitiveType::triangles:
        count = primitives * 3;
        break;
    case DynamicPrimitiveType::quads:
        index_buffer = current_dynamic_draw.quad_index_buffer.get();
        count = primitives * 6;
        break;
    case DynamicPrimitiveType::lines:
        topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
        count = primitives * 2;
        break;
    case DynamicPrimitiveType::points:
        topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
        count = primitives;
        break;
    case DynamicPrimitiveType::triangle_strip: {
        if (primitives == 0 || !begin_draw(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP, *input_layout)) {
            return 0;
        }
        auto* const recording = commands();
        bind_vertex_sources(recording);
        vkCmdDraw(recording, 4, 1, 0, instanced_drawing ? 0u : uniform_state.environment_bases());
        ++draw_call_count;
        return 6;
    }
    default:
        throw RuntimeException("invalid draw mode", true);
    }
    if (count == 0 || index_buffer == VK_NULL_HANDLE || !begin_draw(topology, *input_layout)) {
        return 0;
    }
    bind_index_buffer(index_buffer, 0);
    draw_indexed(static_cast<std::uint32_t>(count), 0, 0);
    return count;
}

std::uint64_t VulkanRendererContext::render(Shader const* shader, ShaderSetupPass const* pass) const {
    auto const& pass_commands = pass->commands;
    auto const* const program = static_cast<VulkanRenderProgram const*>(pass_commands.native_draw.program.get());
    if (program == nullptr) {
        return 0;
    }
    current_program = program;
    instanced_drawing = VulkanRenderer::instance()->input_layout_cache.layout(program->input_layout).instanced;
    instance_count = 0;
    texture_units = {};
    texture_units_changed = true;
    pass_state = {};
    for (auto const& command : pass_commands.pass_commands) {
        std::visit([&](auto const& typed) { apply_pass_command(typed); }, command);
    }
    apply_pass_render_state();
    build_pipeline_key();
    build_pass_depth_stencil();
    uniform_state.update_state_block(*program);
    auto const pass_fade = instanced_drawing ? 1.0f : default_sky_light_factor();
    for (auto const& stage : program->stages) {
        uniform_state.write_group(stage.pass_uniforms, nullptr, pass_fade);
    }
    if (dynamic_draw != nullptr) {
        write_object_constants(nullptr);
        return draw_dynamic(*static_cast<VulkanDynamicDraw*>(dynamic_draw), pass->bind_setup);
    }
    std::uint64_t drawn = 0;
    if (shader->first_static_queue != nullptr) {
        write_object_constants(nullptr);
        for (auto const* queue = shader->first_static_queue; queue != nullptr; queue = queue->next_within_state) {
            apply_queue_commands(pass_commands.queue_commands, queue, nullptr);
            drawn += draw_render_queue(queue);
        }
    }
    if (shader->first_moveable_queue != nullptr) {
        drawn += instanced_drawing ? draw_instanced_queues(shader, pass) : draw_moveable_queues(shader, pass);
    }
    return drawn;
}

void VulkanRendererContext::draw_dynamic_primitives(VulkanDynamicDraw& current_dynamic_draw) {
    if (current_dynamic_draw.shader == nullptr) {
        return;
    }
    dynamic_draw = &current_dynamic_draw;
    auto const rendered = current_dynamic_draw.shader->flush_render_state(this);
    dynamic_draw = nullptr;
    rendered_index_count += rendered;
}

}
