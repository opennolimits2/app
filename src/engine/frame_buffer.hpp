#pragma once

#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct RenderBuffer;
struct RendererContext;
struct Texture;

enum class FrameBufferUsage : std::uint32_t {
    none = 0,
    forward = 1,
    shadow_map = 2,
    linear_depth = 3,
    deferred = 4,
    postfx = 5,
    diffuse_decal = 6,
    depth_copy = 7,
    smaa = 8,
    coverage = 9,
    mirror_resolve = 0xb,
    srgb_detection = 0xc,
    temporal_emission = 0xd,
    motion_vectors = 0xf,
    video_export = 0x10,
};

enum class FrameBufferStatus : std::int32_t {
    complete = 0,
    incomplete = 1,
    unsupported = 2,
    incompatible = 3,
};

struct FrameBuffer : RefObject {
    static constexpr std::size_t attachment_count = 6;
    static constexpr std::size_t depth_attachment_index = 5;

    explicit FrameBuffer(FrameBufferUsage usage);
    ~FrameBuffer() override;
    virtual void begin_modify();
    virtual void attach_color_texture(RendererContext* context, std::shared_ptr<Texture> const* texture, std::int32_t index) = 0;
    virtual void attach_color_render_buffer(RendererContext* context, std::shared_ptr<RenderBuffer> const* render_buffer, std::int32_t index) = 0;
    virtual void attach_depth_texture(RendererContext* context, std::shared_ptr<Texture> const* texture) = 0;
    virtual void attach_depth_render_buffer(RendererContext* context, std::shared_ptr<RenderBuffer> const* render_buffer) = 0;
    virtual FrameBufferStatus check_status(RendererContext* context, bool report) = 0;
    virtual void end_modify(RendererContext* context) = 0;
    virtual FrameBuffer* unused_slot_twelve() = 0;
    virtual FrameBuffer* unused_slot_thirteen() = 0;

    std::int32_t width = 0;
    std::int32_t height = 0;
    std::uint8_t sample_count = 0;
    bool sample_count_mismatch = false;
    std::array<std::shared_ptr<Texture>, attachment_count> textures = {};
    std::array<std::shared_ptr<RenderBuffer>, attachment_count> render_buffers = {};
    std::uint32_t attachment_bits = 0;

    void reset_attachment_sizes();
    void add_attachment_size(std::int32_t attachment_width, std::int32_t attachment_height, std::uint8_t attachment_sample_count);
    FrameBufferStatus check_attachment_sizes(bool report);
};
}
