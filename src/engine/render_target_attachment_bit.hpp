#pragma once

#include "engine/flags.hpp"
#include "engine/frame_buffer.hpp"

#include <cstdint>

namespace engine {
enum class RenderTargetAttachmentBit : std::uint32_t {
    frame_buffer_usage = 0x1f,
    ground_fog = 0x20,
    sun_shadows = 0x40,
    point_light = 0x80,
    spot_shadow_light = 0x100,
    spot_cookie_light = 0x200,
    spot_shadow_cookie_light = 0x400,
    any_light = 0x800,
    clip_plane = 0x1000,
};
}

template <>
inline constexpr bool is_flag_enum<engine::RenderTargetAttachmentBit> = true;

namespace engine {
inline constexpr auto light_attachment_bits = RenderTargetAttachmentBit::point_light | RenderTargetAttachmentBit::spot_shadow_light |
                                              RenderTargetAttachmentBit::spot_cookie_light | RenderTargetAttachmentBit::spot_shadow_cookie_light |
                                              RenderTargetAttachmentBit::any_light;

inline RenderTargetAttachmentBit render_target_attachment_bits{};

constexpr FrameBufferUsage frame_buffer_usage(RenderTargetAttachmentBit bits) {
    return static_cast<FrameBufferUsage>(bits & RenderTargetAttachmentBit::frame_buffer_usage);
}

constexpr RenderTargetAttachmentBit with_frame_buffer_usage(RenderTargetAttachmentBit bits, FrameBufferUsage usage) {
    return (bits & ~RenderTargetAttachmentBit::frame_buffer_usage) |
           (static_cast<RenderTargetAttachmentBit>(usage) & RenderTargetAttachmentBit::frame_buffer_usage);
}
}
