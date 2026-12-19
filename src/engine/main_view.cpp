#include "engine/main_view.hpp"

#include "engine/ambient_occlusion_helper.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/gui/gui.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/render_targets.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/texture.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {

namespace {

constexpr std::int32_t FIRST_VIEW_TEXTURE_SLOT = 6;
constexpr std::int32_t SECOND_VIEW_TEXTURE_SLOT = 7;

}

FrameBuffer* MainView::current_postfx_frame_buffer() const {
    return postfx_frame_buffers[postfx_current_index].get();
}

void MainView::read_pixels(RendererContext* context, gui::Rect const& viewport, PixelFormat format, ReadColorPixelsCache* capture, void* destination) {
    if (capture->start_read(context, current_postfx_frame_buffer(), 0, &viewport, format, false)) {
        capture->finish_read(context, false, destination);
    }
}

void MainView::reset_flags() {
    for (auto& target : temporal_emission_targets) {
        target.contents_defined = false;
    }
}

void MainView::begin_render(gui::Rect const* viewport) const {
    set_global_texture(FIRST_VIEW_TEXTURE_SLOT, float_color_fallback_texture);
    set_global_texture(SECOND_VIEW_TEXTURE_SLOT, float_color_fallback_texture);
    std::array<std::int32_t, 2> const window_size = {1, 1};
    Renderer::instance()->set_screen_layout(&window_size, viewport);
}

void MainView::end_render() const {
    release_global_textures(FIRST_VIEW_TEXTURE_SLOT, 1);
    release_global_textures(SECOND_VIEW_TEXTURE_SLOT, 1);
    std::array<std::int32_t, 2> const window_size = {};
    gui::Rect const screen_viewport;
    Renderer::instance()->set_screen_layout(&window_size, &screen_viewport);
}

void MainView::bind_second_postfx_target(RendererContext* context, gui::Rect const* viewport, RenderTargetClear clear_buffers) const {
    auto* const target = postfx_frame_buffers[postfx_next_index].get();
    context->set_render_target(target, viewport, &clear_buffers);
}

void MainView::bind_postfx_target(RendererContext* context, gui::Rect const* viewport, RenderTargetClear clear_buffers) const {
    auto* const target = postfx_frame_buffers[postfx_current_index].get();
    context->set_render_target(target, viewport, &clear_buffers);
}

}

namespace engine {
namespace {
constexpr std::size_t FIRST_GLOBAL_TEXTURE_REFERENCE = 6;

constexpr std::size_t SECOND_GLOBAL_TEXTURE_REFERENCE = 7;
}

MainView::MainView(std::uint16_t const* view_flags, gui::Size view_size, gui::Size view_render_size, std::uint8_t view_msaa) {
    normal_texture = {};
    albedo_texture = {};
    material_texture = {};
    emission_texture = {};
    linear_depth_texture = {};
    motion_vector_texture = {};
    for (auto& target : temporal_emission_targets) {
        target.texture = {};
        target.contents_defined = false;
    }
    temporal_emission_indices = {0xff, 0xff, 0xff};
    float_color_fallback_texture = {};
    white_texture = {};
    scene_color_texture = {};
    resolved_linear_depth_texture = {};
    previous_linear_depth_texture = {};
    ambient_occlusion = nullptr;
    light_shafts_texture = {};
    postfx_textures = {};
    flags = *view_flags;
    size = view_size;
    render_size = view_render_size;
    msaa = view_msaa;
    postfx_current_index = 0;
    postfx_next_index = 1;
    previous_view_first_eye = Matrix4x3rm<float>::identity();
    previous_view_second_eye = Matrix4x3rm<float>::identity();
    postfx_texture_shared = {};
}

MainView::~MainView() {
    auto const& references = RendererLightState::instance().global_textures;
    auto const references_view_texture = [&](std::size_t index) {
        auto const* object = static_cast<void const*>(references[index].get());
        return object == static_cast<void const*>(resolved_linear_depth_texture.get()) ||
               object == static_cast<void const*>(previous_linear_depth_texture.get()) ||
               object == static_cast<void const*>(float_color_fallback_texture.get());
    };
    auto const release_references = [] {
        release_global_textures(FIRST_GLOBAL_TEXTURE_REFERENCE, 1);
        release_global_textures(SECOND_GLOBAL_TEXTURE_REFERENCE, 1);
        std::array<std::int32_t, 2> const window_size = {};
        gui::Rect const screen_viewport;
        Renderer::instance()->set_screen_layout(&window_size, &screen_viewport);
    };
    if (references_view_texture(FIRST_GLOBAL_TEXTURE_REFERENCE)) {
        release_references();
    }
    if (references_view_texture(SECOND_GLOBAL_TEXTURE_REFERENCE)) {
        release_references();
    }
    postfx_textures[1].reset();
    postfx_textures[0].reset();
    light_shafts_texture.reset();
    ambient_occlusion.reset();
}

namespace {
constexpr std::int32_t FIRST_DEPTH_TEXTURE_SLOT = 6;

constexpr std::int32_t SECOND_DEPTH_TEXTURE_SLOT = 7;

void bind_depth_texture_pair(std::shared_ptr<Texture> const& first, std::shared_ptr<Texture> const& second, gui::Rect const* viewport) {
    set_global_texture(FIRST_DEPTH_TEXTURE_SLOT, first);
    set_global_texture(SECOND_DEPTH_TEXTURE_SLOT, second);
    std::array<std::int32_t, 2> const window_size = {second->size.width, second->size.height};
    engine::Renderer::instance()->set_screen_layout(&window_size, viewport);
}
}

void MainView::bind_resolved_depth(gui::Rect const* viewport) const {
    bind_depth_texture_pair(resolved_linear_depth_texture, resolved_linear_depth_texture, viewport);
}

void MainView::bind_light_volume_depth(gui::Rect const* viewport) const {
    bind_depth_texture_pair(previous_linear_depth_texture, previous_linear_depth_texture, viewport);
}

void MainView::bind_light_volume_color(gui::Rect const* viewport) const {
    bind_depth_texture_pair(resolved_linear_depth_texture, previous_linear_depth_texture, viewport);
}
}
