#pragma once

#include "engine/float_curve.hpp"
#include "engine/gui/gui_timer_callback.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/pixel_format.hpp"
#include "engine/smaa_lookup_textures.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace engine {
struct JobState;
struct MainView;
struct RenderBuffer;
struct RendererContext;
struct Shader;
struct Texture;
struct ViewState;
struct FrameBuffer;

inline constexpr std::size_t COPY_EMISSION_PROGRAM_INDEX = 0;
inline constexpr std::size_t EDGE_DETECTION_PROGRAM_INDEX = 1;
inline constexpr std::size_t NEIGHBORHOOD_BLENDING_PROGRAM_INDEX = 2;
inline constexpr std::size_t NEIGHBORHOOD_BLENDING_EMISSION_PROGRAM_INDEX = 3;
inline constexpr std::size_t BLENDING_WEIGHT_PROGRAM_FIRST_INDEX = 4;
inline constexpr std::size_t BLENDING_WEIGHT_PROGRAM_COUNT = 7;

enum class SmaaBuildState : std::uint8_t {
    idle = 0,
    ready = 1,
    wait_renderer_idle = 2,
    acquire_lookup_textures = 3,
    create_edge_texture = 4,
    create_render_buffers = 5,
    create_edge_detection_program = 6,
    create_blending_weight_program = 7,
    create_neighborhood_blending_program = 8,
    create_neighborhood_blending_emission_program = 9,
    create_forward_buffer_program = 10,
    create_copy_emission_program = 11,
    finish = 12,
};

struct SMAAManager {
    std::array<std::shared_ptr<Texture>, 2> edge_textures{};
    std::shared_ptr<RenderBuffer> depth_buffer;
    std::array<IntrusivePointer<FrameBuffer>, 2> edge_frame_buffers{};
    std::shared_ptr<Shader> forward_buffer_program;
    gui::Size size;
    IntrusivePointer<gui::GuiTimerCallback> update_timer;
    IntrusivePointer<SMAALookupTextures> lookup_textures;
    std::array<std::shared_ptr<Shader>, 11> programs{};
    FloatCurve history_weight_by_frame_rate;
    std::uint32_t last_update_time = 0;
    gui::Size requested_size;
    SmaaBuildState requested_mode = SmaaBuildState::idle;
    bool has_edge_textures = false;
    bool has_render_buffers = false;
    bool forced_flag = false;
    bool temporal_history = false;

    explicit SMAAManager(bool use_temporal_history);
    ~SMAAManager();
    void reset();
    void update(std::uint32_t time);
    void complete_requested_mode();
    bool create_edge_texture();
    bool create_render_buffers();
    bool create_edge_detection_program();
    bool create_blending_weight_program();
    bool create_neighborhood_blending_program(bool emission_only);
    bool create_forward_buffer_program();
    bool create_copy_emission_program();
    IntrusivePointer<HighLevelShaderDescription> create_shader_description();
    void copy_emission_pass(RendererContext* context, MainView* view, gui::Rect const* viewport, float exposure);
    void edge_detection_pass(RendererContext* context, gui::Rect const* viewport);
    void blending_weight_pass(RendererContext* context, gui::Rect const* viewport, std::uint8_t blend_weight_shader_type);
    void neighborhood_blending_emission_pass(RendererContext* context, MainView* view, gui::Rect const* viewport);
    void resolve_temporal_pass(RendererContext* context, MainView* view, ViewState* view_state, bool subpixel_morphological, float scale);

private:
    static bool create_post_effect_shader(std::shared_ptr<Shader>& target, JobState& job, char const* path_text, char const* define);
};

IntrusivePointer<SMAALookupTextures> acquire_smaa_lookup_textures(JobState& job);

}
