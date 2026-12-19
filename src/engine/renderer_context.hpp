#pragma once

#include "engine/flags.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mirror_mode.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct BackBufferSize;
struct FrameBuffer;
struct Renderer;
struct Shader;
struct ShaderSetupPass;
struct Texture;

using ViewportRectangle = gui::Rect;

enum class ClearBuffer : std::uint8_t {
    color = 0x1,
    depth = 0x2,
    stencil = 0x4,
};

enum class RenderTargetClear : std::uint8_t {
    color = 0x1,
    depth_stencil = 0x2,
};

enum class RendererContextBoolean : std::uint32_t {
    vertical_sync = 0,
    multisampling = 1,
};
}

template <>
inline constexpr bool is_flag_enum<engine::ClearBuffer> = true;

template <>
inline constexpr bool is_flag_enum<engine::RenderTargetClear> = true;

namespace engine {

struct RendererContext {
    virtual ~RendererContext() = default;

    void* dynamic_draw = nullptr;
    Renderer* renderer = nullptr;
    std::uint32_t lock_count = 0;
    std::int32_t use_count = 0;
    std::uint32_t clear_color = 0;
    std::int32_t clear_stencil = 0;

    virtual bool get_boolean(RendererContextBoolean type) const = 0;
    virtual void set_boolean(RendererContextBoolean type, bool value) const = 0;
    virtual void apply_settings();
    virtual void set_depth_range(float near, float far) const = 0;
    virtual void set_culling(bool enabled) const = 0;
    virtual void set_front_face_clockwise(bool clockwise) const = 0;
    virtual void set_polygon_offset(bool enabled, float factor, float units) const = 0;
    virtual void insert_marker(char const* name) const;
    virtual void set_texture_lod_bias(float bias) const = 0;
    virtual void set_texture_filtering(std::int32_t level) const = 0;
    virtual std::uint64_t render(Shader const* shader, ShaderSetupPass const* pass) const = 0;
    virtual void present_to_head_mounted_display(FrameBuffer* frame_buffer, MirrorMode mode, std::int32_t view_index,
                                                 std::int32_t view_count, gui::Rect const& viewport) = 0;
    virtual void clear(ClearBuffer const* buffers, std::uint32_t color, std::int32_t stencil) = 0;
    virtual void set_viewport(ViewportRectangle const* rectangle) const = 0;
    virtual void set_render_target(FrameBuffer* target, ViewportRectangle const* rectangle, RenderTargetClear const* clear_buffers) = 0;
    virtual FrameBuffer* get_render_target() const = 0;
    virtual void copy_frame_buffer_to_texture(FrameBuffer const* source, ViewportRectangle const* rectangle, std::int32_t x_offset,
                                              std::int32_t y_offset, Texture const* texture, std::int32_t level,
                                              std::uint32_t cube_face) const = 0;
    virtual void blit(FrameBuffer* source, FrameBuffer* target, std::array<std::int32_t, 2> const* position,
                      std::array<std::int32_t, 2> const* size, std::array<std::int32_t, 2> const* destination) = 0;
    virtual void finish_frame() const = 0;
    virtual void flush_commands() = 0;
    virtual void make_current();
    virtual void unused_slot_twenty_three();
    virtual void unused_slot_twenty_four();
    virtual void done_current();
    virtual std::uint32_t unlock_completely();
    virtual void relock(std::uint32_t count);
    virtual void lock() = 0;
    virtual void unlock() = 0;

    static RendererContext* acquire(Renderer* renderer, bool* locked);
    void release(bool locked);
    bool validate_viewport(ViewportRectangle const* rectangle, BackBufferSize* size) const;
    void unbind_render_target_textures(FrameBuffer const* target) const;
    static void store_viewport_state(BackBufferSize const* size, ViewportRectangle const* rectangle);
    IntrusivePointer<RefObject> retained_render_target();
    std::uint64_t render_shader_passes(Shader const* shader);
    std::uint64_t render_pass_for_lights(Shader const* shader, ShaderSetupPass const* pass);
};

ViewportRectangle current_viewport(RendererContext* context);

}
