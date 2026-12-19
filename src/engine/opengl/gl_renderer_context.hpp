#pragma once

#include "engine/application_callback_handler.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/opengl/gl_frame_buffer.hpp"
#include "engine/read_color_pixels_cache.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer_context.hpp"
#include "engine/thread.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine {
struct IndexList;
struct RenderQueue;
struct VertexBufferBindSetup;
}

namespace engine::opengl {
struct GLRendererContext : RendererContext {
    void bind_back_buffer();
    bool get_boolean(RendererContextBoolean type) const override;
    void set_boolean(RendererContextBoolean type, bool value) const override;
    void set_depth_range(float near, float far) const override;
    void set_culling(bool enabled) const override;
    void set_front_face_clockwise(bool clockwise) const override;
    void set_polygon_offset(bool enabled, float factor, float units) const override;
    void clear(ClearBuffer const* buffers, std::uint32_t color, std::int32_t stencil) override;
    void set_viewport(ViewportRectangle const* rectangle) const override;
    void set_render_target(FrameBuffer* target, ViewportRectangle const* rectangle, RenderTargetClear const* clear_buffers) override;
    GLFrameBuffer* get_render_target() const override;
    void release_render_target(GLFrameBuffer const* target);
    void finish_frame() const override;
    void flush_commands() override;
    void insert_marker(char const* name) const override;
    void set_texture_lod_bias(float bias) const override;
    void set_texture_filtering(std::int32_t level) const override;
    std::uint64_t render(Shader const* shader, ShaderSetupPass const* pass) const override;
    void present_to_head_mounted_display(FrameBuffer* frame_buffer, MirrorMode mode, std::int32_t view_index, std::int32_t view_count,
                                         gui::Rect const& viewport) override;
    void copy_frame_buffer_to_texture(FrameBuffer const* source, ViewportRectangle const* rectangle, std::int32_t x_offset, std::int32_t y_offset,
                                      Texture const* texture, std::int32_t level, std::uint32_t cube_face) const override;
    void blit(FrameBuffer* source, FrameBuffer* target, std::array<std::int32_t, 2> const* position, std::array<std::int32_t, 2> const* size,
              std::array<std::int32_t, 2> const* destination) override;
    virtual bool flush() = 0;
    virtual void present() = 0;
    std::uint64_t draw_render_queue(RenderQueue const* queue, std::shared_ptr<VertexBufferBindSetup> const& bind_setup) const;
    std::uint64_t draw_static_queues(Shader const* shader, ShaderSetupPass const* pass) const;
    std::uint64_t draw_dynamic_objects(ShaderSetupPass const* pass, RenderQueue const* queue) const;
    std::uint64_t draw_instanced_objects(Shader const* shader, ShaderSetupPass const* pass, RenderQueue const* queue) const;
    std::uint64_t draw_single_index_list(IndexList const& list, std::int32_t base_vertex) const;
    std::uint64_t draw_index_ranges(RenderQueue const* queue, std::int32_t base_vertex) const;
    std::uint64_t draw_strips(RenderQueue const* queue, std::int32_t base_vertex, std::uint64_t drawn) const;
};
}
