#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct AmbientOcclusionHelper;
struct RendererContext;
enum class RenderTargetClear : std::uint8_t;
struct Texture;

enum class PixelFormat : std::uint8_t;
struct FrameBuffer;
struct ReadColorPixelsCache;

struct TemporalEmissionTarget {
    std::shared_ptr<Texture> texture;
    IntrusivePointer<FrameBuffer> frame_buffer;
    bool contents_defined = false;
};

struct MainView {
    IntrusivePointer<FrameBuffer> deferred_frame_buffer;
    IntrusivePointer<FrameBuffer> forward_frame_buffer;
    IntrusivePointer<FrameBuffer> linear_depth_frame_buffer;
    IntrusivePointer<FrameBuffer> resolved_linear_depth_frame_buffer;
    IntrusivePointer<FrameBuffer> previous_linear_depth_frame_buffer;
    IntrusivePointer<FrameBuffer> diffuse_decal_frame_buffer;
    IntrusivePointer<FrameBuffer> motion_vector_frame_buffer;
    std::shared_ptr<Texture> normal_texture;
    std::shared_ptr<Texture> albedo_texture;
    std::shared_ptr<Texture> material_texture;
    std::shared_ptr<Texture> emission_texture;
    std::shared_ptr<Texture> linear_depth_texture;
    std::shared_ptr<Texture> motion_vector_texture;
    std::array<TemporalEmissionTarget, 3> temporal_emission_targets{};
    std::array<std::uint8_t, 3> temporal_emission_indices{};
    std::shared_ptr<Texture> float_color_fallback_texture;
    std::shared_ptr<Texture> white_texture;
    std::shared_ptr<Texture> scene_color_texture;
    std::shared_ptr<Texture> resolved_linear_depth_texture;
    std::shared_ptr<Texture> previous_linear_depth_texture;
    std::unique_ptr<AmbientOcclusionHelper> ambient_occlusion;
    std::shared_ptr<Texture> light_shafts_texture;
    IntrusivePointer<FrameBuffer> light_shafts_frame_buffer;
    std::array<std::shared_ptr<Texture>, 2> postfx_textures{};
    std::array<IntrusivePointer<FrameBuffer>, 2> postfx_frame_buffers{};
    std::array<std::uint8_t, 2> postfx_texture_shared{};
    std::uint16_t flags = 0;
    gui::Size size;
    gui::Size render_size;
    std::uint8_t msaa = 0;
    std::uint8_t postfx_current_index = 0;
    std::uint8_t postfx_next_index = 0;
    Matrix4x3rm<float> previous_view_first_eye;
    Matrix4x3rm<float> previous_view_second_eye;

    MainView(std::uint16_t const* view_flags, gui::Size view_size, gui::Size view_render_size, std::uint8_t view_msaa);
    MainView(MainView const&) = delete;
    MainView& operator=(MainView const&) = delete;
    ~MainView();
    void begin_render(gui::Rect const* viewport) const;
    void end_render() const;
    void bind_second_postfx_target(RendererContext* context, gui::Rect const* viewport, RenderTargetClear clear_buffers) const;
    void bind_postfx_target(RendererContext* context, gui::Rect const* viewport, RenderTargetClear clear_buffers) const;
    void bind_resolved_depth(gui::Rect const* viewport) const;
    void bind_light_volume_depth(gui::Rect const* viewport) const;
    void bind_light_volume_color(gui::Rect const* viewport) const;
    FrameBuffer* current_postfx_frame_buffer() const;
    void read_pixels(RendererContext* context, gui::Rect const& viewport, PixelFormat format, ReadColorPixelsCache* capture, void* destination);
    void reset_flags();
};
}
