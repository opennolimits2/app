#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/render_program.hpp"
#include "engine/renderer_context.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <mutex>
#include <vector>

namespace engine {
struct GameObject;
struct RenderQueue;
struct Shader;
struct ShaderSetupPass;
struct Texture;
}

namespace engine::dx11 {

struct Direct3D11FrameBuffer;
struct Direct3D11RenderProgram;

struct Direct3D11RendererContext : RendererContext {
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> device_context;
    std::recursive_mutex mutex;

    bool get_boolean(RendererContextBoolean type) const override;
    void set_boolean(RendererContextBoolean type, bool value) const override;
    void apply_settings() override;
    void set_depth_range(float near_depth, float far_depth) const override;
    void set_culling(bool enabled) const override;
    void set_front_face_clockwise(bool clockwise) const override;
    void set_polygon_offset(bool enabled, float factor, float units) const override;
    void set_texture_lod_bias(float bias) const override;
    void set_texture_filtering(std::int32_t level) const override;
    std::uint64_t render(Shader const* shader, ShaderSetupPass const* pass) const override;
    void present_to_head_mounted_display(FrameBuffer* frame_buffer, MirrorMode mode, std::int32_t view_index, std::int32_t view_count,
                                         gui::Rect const& viewport) override;
    void clear(ClearBuffer const* buffers, std::uint32_t color, std::int32_t stencil) override;
    void set_viewport(ViewportRectangle const* rectangle) const override;
    void set_render_target(FrameBuffer* target, ViewportRectangle const* rectangle, RenderTargetClear const* clear_buffers) override;
    FrameBuffer* get_render_target() const override;
    void copy_frame_buffer_to_texture(FrameBuffer const* source, ViewportRectangle const* rectangle, std::int32_t x_offset, std::int32_t y_offset,
                                      Texture const* texture, std::int32_t level, std::uint32_t cube_face) const override;
    void blit(FrameBuffer* source, FrameBuffer* target, std::array<std::int32_t, 2> const* position, std::array<std::int32_t, 2> const* size,
              std::array<std::int32_t, 2> const* destination) override;
    void finish_frame() const override;
    void flush_commands() override;
    void make_current() override;
    void unused_slot_twenty_three() override;
    void unused_slot_twenty_four() override;
    void done_current() override;
    void relock(std::uint32_t count) override;
    void lock() override;
    void unlock() override;

    void bind_render_target(Direct3D11FrameBuffer* target, ViewportRectangle const* rectangle);
    void bind_default_render_target();
    void unbind_frame_buffer(Direct3D11FrameBuffer const* frame_buffer);
    void unbind_all_shader_resources() const;
    void unbind_shader_resource(ID3D11ShaderResourceView const* view) const;
    void wait_for_event_query(ID3D11Query* query, bool flush) const;

    template <typename Command>
    void apply_pass_command(Command const&, std::uint32_t&) const {
    }
    void apply_pass_command(DisableDepthWritesCommand const& command, std::uint32_t& wanted) const;
    void apply_pass_command(StencilCommand const& command, std::uint32_t& wanted) const;
    void apply_pass_command(PolygonOffsetCommand const& command, std::uint32_t& wanted) const;
    void apply_pass_command(DisableCullingCommand const& command, std::uint32_t& wanted) const;
    void apply_pass_command(LightCommand const& command, std::uint32_t& wanted) const;
    void apply_pass_command(SunLightCommand const& command, std::uint32_t& wanted) const;
    void apply_pass_command(TextureCommand const& command, std::uint32_t& wanted) const;
    void apply_pass_command(TextureSlotCommand const& command, std::uint32_t& wanted) const;
    void apply_queue_commands(std::vector<QueueCommand> const& commands, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(EntityParametersCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(FadeCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(EntityTextureCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(AnimatedTextureCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(EntityVideoTextureCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(ObjectTextureCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void bind_texture(std::uint32_t unit, Texture const* texture, bool with_sampler) const;
    void bind_environment_constants(ID3D11Buffer* vertex_buffer, ID3D11Buffer* pixel_buffer, std::int32_t vertex_count, std::int32_t pixel_count) const;
    void upload_environment_constants(std::vector<Vector4<float>> const& shadow, ID3D11Buffer* buffer, std::int32_t count) const;
    void set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY topology) const;
    void bind_index_buffer(ID3D11Buffer* buffer) const;
    void draw_indexed(UINT count, UINT first, INT base_vertex) const;
    std::uint64_t draw_render_queue(RenderQueue const* queue) const;
    std::uint64_t draw_index_lists(RenderQueue const* queue, INT base_vertex) const;
    std::uint64_t draw_generated_indices(RenderQueue const* queue, INT base_vertex) const;
    std::uint64_t draw_index_ranges(RenderQueue const* queue, INT base_vertex) const;
    std::uint64_t draw_strips(RenderQueue const* queue, INT base_vertex) const;
    std::uint64_t draw_moveable_queues(Shader const* shader, ShaderSetupPass const* pass, Direct3D11RenderProgram const& program, ID3D11Buffer* vertex_buffer,
                                       ID3D11Buffer* pixel_buffer) const;
    std::uint64_t draw_instanced_queues(Shader const* shader, ShaderSetupPass const* pass, Direct3D11RenderProgram const& program, ID3D11Buffer* vertex_buffer,
                                        ID3D11Buffer* pixel_buffer) const;
    void copy_texture_region(ID3D11Texture2D* source, ID3D11Texture2D* destination, D3D11_TEXTURE2D_DESC const& destination_description,
                             UINT destination_subresource, UINT destination_level, bool destination_cube, UINT destination_face,
                             std::array<std::int32_t, 2> const& source_position, std::array<std::int32_t, 2> const& size,
                             std::array<std::int32_t, 2> const& destination_position) const;
    void render_quad(ID3D11Texture2D* source, ID3D11Texture2D* destination, D3D11_TEXTURE2D_DESC const& destination_description, UINT destination_level,
                     bool destination_cube, UINT destination_face, std::array<std::int32_t, 2> const& source_position,
                     std::array<std::int32_t, 2> const& source_size, std::array<std::int32_t, 2> const& destination_position,
                     std::array<std::int32_t, 2> const& destination_size, bool half_texel_correction) const;
    void mirror_to_back_buffer(ID3D11Texture2D* texture, MirrorMode mode, gui::Size const& content) const;
    static bool is_blue_green_red_format(DXGI_FORMAT format);
    static bool is_red_green_blue_format(DXGI_FORMAT format);
    static bool is_copy_compatible(DXGI_FORMAT source, DXGI_FORMAT destination);
    static bool is_quad_copy_format(DXGI_FORMAT format);
    static DXGI_FORMAT typed_view_format(DXGI_FORMAT format, bool srgb);
};

}
