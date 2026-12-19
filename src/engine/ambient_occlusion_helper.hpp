#pragma once

#include "engine/ambient_occlusion_programs.hpp"
#include "engine/bitmap.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/main_view.hpp"
#include "engine/post_effect_render_states.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/smaa_manager.hpp"
#include "engine/texture.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct ChromaticAberration;
struct DynamicDraw;
struct PostEffectFlags;

struct AmbientOcclusionHelper {
    std::shared_ptr<Texture> first_blur_texture;
    std::shared_ptr<Texture> second_blur_texture;
    std::shared_ptr<Texture> down_sampled_texture;
    std::shared_ptr<Texture> kernel_texture;
    IntrusivePointer<FrameBuffer> first_blur_frame_buffer;
    IntrusivePointer<FrameBuffer> second_blur_frame_buffer;
    IntrusivePointer<FrameBuffer> down_sampled_frame_buffer;
    IntrusivePointer<PostEffectRenderStates> post_effect_render_states;
    std::unique_ptr<SMAAManager> state;
    std::unique_ptr<AmbientOcclusionPrograms> programs;
    std::array<double, 2> quarter_scale = {1.0, 1.0};
    std::array<float, 4> inverse_scales = {1.0f, 1.0f, 1.0f, 1.0f};
    bool initialized = false;
    bool texture_origin_lower_left = false;

    AmbientOcclusionHelper() = default;
    AmbientOcclusionHelper(AmbientOcclusionHelper const&) = delete;
    AmbientOcclusionHelper& operator=(AmbientOcclusionHelper const&) = delete;
    ~AmbientOcclusionHelper();
    void reset();
    bool initialize(JobState& job, gui::Size const* size, AmbientOcclusionOption const* options);
    std::int32_t run_blur_passes(RendererContext* context, std::int32_t count, std::int32_t const* kernel_widths, std::int32_t start_index,
                                 std::shared_ptr<Texture>* input);
    void render_depth_of_field(RendererContext* context, MainView* view, gui::Rect const* viewport, float near_blur, float far_blur);
    void render_bloom(RendererContext* context, MainView* view, gui::Rect const* viewport, bool bloom, bool light_shafts);
    void render_color_grading(RendererContext* context, MainView* view, gui::Rect const* viewport, PostEffectFlags const* flags,
                              ChromaticAberration const* chromatic_aberration, Vector4<float> const* secondary_tangents);
    void render_ambient_occlusion(RendererContext* context, MainView* view, ViewState* view_state, bool first_pass);
    void render_post_effects(RendererContext* context, MainView* view, ViewState* view_state, PostEffectFlags const* flags,
                             ChromaticAberration const* chromatic_aberration);
    void render_antialiasing(RendererContext* context, MainView* view, ViewState* view_state, std::uint8_t blend_weight_shader_type);
    void render_sharpness(RendererContext* context, MainView* view, gui::Rect const* viewport, float sharpness);
    bool ambient_occlusion_ready();
    Vector2<float> lower_texture_corner() const;
    Vector2<float> upper_texture_corner() const;
    FrameBuffer* blur_frame_buffer(std::int32_t index);
    std::shared_ptr<Texture>& blur_texture(std::int32_t index);

private:
    static std::shared_ptr<Texture> acquire_kernel_texture();
    static bool create_blur_texture(std::shared_ptr<Texture>& texture, gui::Size const& size);
    static bool create_blur_frame_buffer(IntrusivePointer<FrameBuffer>& frame_buffer, std::shared_ptr<Texture> const& texture);
    static gui::Rect target_rectangle(FrameBuffer const* frame_buffer);
    static void set_target(RendererContext* context, FrameBuffer* frame_buffer, gui::Rect const& rectangle);
    static void fill_blur_parameters(std::array<Vector4<float>, 32>& environment, std::size_t count, std::array<float, 16> const& weights,
                                     std::array<float, 16> const& offsets, float step, bool horizontal);
    static void draw_fullscreen_triangle_with_texture_rectangle(DynamicDraw* draw, gui::Size const* target_size, Vector2<float> const* lower,
                                                                Vector2<float> const* upper);
};
}
