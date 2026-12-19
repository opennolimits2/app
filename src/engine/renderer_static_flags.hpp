#pragma once

#include "engine/fullscreen_mode.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/renderer.hpp"

namespace engine {
struct RendererStaticFlags {
    static RendererStaticFlags& instance();

    bool frame_logging_supported = false;
    bool frame_latency_control_available = false;
    bool core_profile_context = false;
    bool fog_active = false;
    bool cube_capture_renders_color = false;
    bool depth_range_zero_to_one = false;
    bool texture_origin_upper_left = false;
    bool half_texel_offset = false;
    MrtSrgbWriteBehaviour mrt_srgb_write_behaviour = MrtSrgbWriteBehaviour::unknown;
    FullscreenMode window_fullscreen_mode = FullscreenMode::windowed;
    bool front_face_clockwise = false;
    FrameLatencyMode frame_latency_mode = FrameLatencyMode::none;
    bool opengl_texture_error_checking = false;
    bool opengl_debug_output = false;
};
}
