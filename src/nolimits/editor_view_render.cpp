#include "nolimits/editor_view_render.hpp"

#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/exposure.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/gui/gui.hpp"
#include "engine/job_state.hpp"
#include "engine/pixel_format.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/gui/splitter_view.hpp"
#include "engine/main_view.hpp"
#include "engine/render_frame_parameters.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_perspective_common_view.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_overlay_panel.hpp"
#include "nolimits/render_scene.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr auto overlay_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color | engine::DynamicVertexFlag::first_texcoord_two;
constexpr auto OVERLAY_TEXTURE_SLOT = std::int32_t{0x2f};
constexpr auto OVERLAY_COLOR = std::uint32_t{0xff};
constexpr auto OVERLAY_MARKER_COLOR = std::uint32_t{0xff000000};
constexpr auto overlay_texture_flags = engine::TextureFlag::srgb | engine::TextureFlag::mipmaps;

constexpr auto MAXIMUM_EDITOR_VIEWS = std::int32_t{4};
constexpr auto ANTIALIASING_RENDER_FLAGS = std::array<std::uint32_t, 6>{0x20, 0, 0, 0, 0x20, 0x20};
constexpr auto retained_render_flag_mask = std::uint32_t{0xffff4e0b};
constexpr auto orthogonal_render_flag_mask = std::uint32_t{0xffff462a};
constexpr auto RETAINED_LAYER_MASK = std::uint32_t{0xffffb7ff};
constexpr auto LAYER_CLEAR_MASK = std::uint32_t{0xffff7fff};
constexpr auto UNASSIGNED_SAMPLE_INDEX = std::uint8_t{0xff};

}

void Editor::render_view_overlay(engine::RendererContext* context, EditView* edit_view, engine::ViewState const* view_state) {
    auto* const shader = view_overlay_shader.get();
    if (park == nullptr || shader == nullptr || (view_state->render_flags & 0x2) == 0) {
        return;
    }
    auto const* const active_view = edit_view->active_view;
    auto const overlay_type = active_view->orthogonal ? edit_view->view_mode.mode : EditorViewType::top;
    auto const& overlay = park->overlays[static_cast<std::size_t>(overlay_type)];
    auto& loaded = view_overlays[static_cast<std::size_t>(overlay_type)];
    if (loaded.image != overlay.image) {
        loaded = {.image = overlay.image};
        engine::JobState job;
        if (auto bitmap = engine::load_bitmap(job, overlay.image); bitmap != nullptr) {
            loaded.width = bitmap->size.width;
            loaded.height = bitmap->size.height;
            loaded.texture = engine::create_texture_from_bitmap(bitmap.get(), engine::PixelFormat::rgba8, &overlay_texture_flags);
        }
    }
    if (loaded.texture == nullptr) {
        return;
    }
    auto flags = overlay_vertex_flags;
    auto* const draw = engine::begin_dynamic_draw(context, shader, &flags);
    engine::set_global_texture(OVERLAY_TEXTURE_SLOT, loaded.texture);
    draw->begin_primitives(engine::DynamicPrimitiveType::quads);
    auto& buffer = *draw;
    buffer.packed_color = OVERLAY_COLOR | (static_cast<std::uint32_t>(~static_cast<std::uint32_t>(overlay.transparency) & 0xff) << std::uint32_t{24});
    buffer.current_color_type = engine::VertexColorFormat::packed;
    auto const aspect = loaded.width == 0 ? 1.0f : static_cast<float>(loaded.height) / static_cast<float>(loaded.width);
    auto const half_width = overlay.size * 0.5f;
    std::array<engine::Vector3<float>, 4> corners;
    active_view->plane_corners(overlay.center, half_width, aspect * half_width, overlay.rotation, corners.data());
    auto const draw_quad = [&](std::array<engine::Vector3<float>, 4>& points) {
        buffer.first_texcoord = {0.0f, 1.0f, 0.0f, 1.0f};
        draw->vertex_at(&points[0].x);
        buffer.first_texcoord = {0.0f, 0.0f, 0.0f, 1.0f};
        draw->vertex_at(&points[1].x);
        buffer.first_texcoord = {1.0f, 0.0f, 0.0f, 1.0f};
        draw->vertex_at(&points[2].x);
        buffer.first_texcoord = {1.0f, 1.0f, 0.0f, 1.0f};
        draw->vertex_at(&points[3].x);
    };
    draw_quad(corners);
    if (overlay_panel != nullptr && overlay_panel->is_open()) {
        auto const marker_extent = active_view->orthogonal ? engine::gui::scale_factor() * 8.0f / active_view->current_zoom() : 1.0f;
        std::array<engine::Vector3<float>, 4> marker;
        for (std::size_t index = 0; index != marker.size(); ++index) {
            auto const edge_middle = (corners[index] + corners[(index + 1) % corners.size()]) * 0.5f;
            marker[index] = overlay.center + engine::normalized(edge_middle - overlay.center) * marker_extent;
        }
        buffer.packed_color = OVERLAY_MARKER_COLOR;
        buffer.current_color_type = engine::VertexColorFormat::packed;
        draw_quad(marker);
    }
    draw->end_primitives();
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(OVERLAY_TEXTURE_SLOT, 1);
}

void Editor::render_view(engine::RendererContext* context, engine::MainView* view, engine::RenderFrameParameters* parameters) {
    if (skips_reflection_cube_map) {
        return;
    }
    auto* const views = obtain_views();
    auto const view_count = views->splitter->pane_count();
    ASSERT(view_count <= MAXIMUM_EDITOR_VIEWS);
    if (view_count < 1) {
        return;
    }
    for (std::int64_t index = 0; index != view_count; ++index) {
        auto* const edit_view = views->views[static_cast<std::size_t>(index)].get();
        if (edit_view->invalidated == 0) {
            continue;
        }
        edit_view->invalidated = 0;
        engine::gui::Rect visible_rectangle;
        edit_view->content_view->visible_rect(&visible_rectangle);
        if (visible_rectangle.width < 1 || visible_rectangle.height < 1) {
            continue;
        }
        engine::gui::Point screen_position;
        engine::gui::Point const visible_origin = {.x = visible_rectangle.x, .y = visible_rectangle.y};
        edit_view->content_view->view_to_screen(&visible_origin, &screen_position);
        engine::gui::Rect const viewport = {.x = screen_position.x,
                                          .y = parameters->viewport.height - (screen_position.y + visible_rectangle.height),
                                          .width = visible_rectangle.width,
                                          .height = visible_rectangle.height};
        edit_view->active_view->update(viewport);
        auto const* const current_settings = settings();
        auto const antialiasing_index = static_cast<std::uint32_t>(current_settings->fsaa) - 1u;
        auto const antialiasing_flags = antialiasing_index > 5u ? std::uint32_t{0} : ANTIALIASING_RENDER_FLAGS[antialiasing_index];
        auto* const active_view = edit_view->active_view;
        auto const layer_mask = static_cast<std::uint32_t>(edit_view->shortcut_mask);
        auto const shortcut_flags = antialiasing_flags | (static_cast<std::uint32_t>(edit_view->shortcut_extra) & retained_render_flag_mask);
        auto const state_flags = active_view->view_state.flags;
        auto const orthogonal_flags = shortcut_flags & orthogonal_render_flag_mask;
        auto const orthogonal_layers = layer_mask & RETAINED_LAYER_MASK;
        auto const orthogonal = has_flag(state_flags, engine::ViewStateFlag::orthographic);
        auto render_flags = orthogonal ? orthogonal_flags : shortcut_flags;
        auto layers = orthogonal ? orthogonal_layers : layer_mask;
        if (!active_view->terrain_toggle_allowed) {
            layers = (layers & ~std::uint32_t{1}) | static_cast<std::uint32_t>(active_view->terrain_always_drawn);
        }
        if ((layers & 1) == 0) {
            layers &= LAYER_CLEAR_MASK;
        }
        auto& view_state = active_view->view_state;
        view_state.render_layer_mask = layers;
        view_state.render_flags = render_flags;
        view_state.variant_mask = edit_view->variant_mask;
        view_state.pass_key = {.view_index = static_cast<std::uint8_t>(index)};
        auto const saved_clear_color = view_state.clear_color;
        auto const saved_own_clear_color = state_flags & engine::ViewStateFlag::own_clear_color;
        view_state.flags = state_flags | engine::ViewStateFlag::own_clear_color;
        view_state.clear_color = current_settings->editor_background_color.channels;
        engine::exposure_value() = 1.0f;
        engine::desaturation = 0;
        engine::brightness() = 1.0f;
        engine::StereoViewSetup camera_setup;
        camera_setup.initialize_play_camera();
        auto* const setup = &camera_setup;
        engine::ViewSetupTiming timing = {.milliseconds = 0, .sample_index = UNASSIGNED_SAMPLE_INDEX, .sample_identifier = 0};
        timing.milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds());
        setup->set(has_flag(view_state.flags, engine::ViewStateFlag::similarity), &view_state.view, nullptr, nullptr, false, false, 0.0f, 1.0f, &timing);
        engine::render_view(context, &view_state, view, setup, false);
        view_state.flags = (view_state.flags & ~engine::ViewStateFlag::own_clear_color) | saved_own_clear_color;
        view_state.clear_color = saved_clear_color;
        view->bind_postfx_target(context, &viewport, {});
        render_view_overlay(context, edit_view, &view_state);
        render_view_grid(context, edit_view, &view_state, &visible_rectangle);
        render_selection_rectangle(context, edit_view);
        engine::gui::Size const viewport_size = {.width = viewport.width, .height = viewport.height};
        edit_view->present_offscreen(context, view->postfx_frame_buffers[view->postfx_current_index].get(), &screen_position, &viewport_size);
    }
}
}
