#pragma once

#include "engine/application_callback_handler.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/render_frame_parameters.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "engine/virtual_reality_device.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct StereoParameters;
}

namespace nolimits {
struct Play;
struct PlayViews;

struct FrameAverager {
    std::vector<engine::Vector2<float>> samples;
    bool compute_pre_or_post_camera_called = false;

    FrameAverager();
    void prepare_play_views(PlayViews* views, Play* play, engine::RenderFrameParameters* parameters, bool updates_wind_sound, engine::VirtualRealityDevice* display,
                            engine::StereoViewSetup* setup, engine::ViewState* view_state);
    void focus_depth_of_field(engine::StereoViewSetup const* setup, float horizontal, float vertical) const;
    static FrameAverager* instance();
    static std::unique_ptr<FrameAverager>& instance_owner();

private:
    static void default_stereo_parameters(engine::StereoParameters& stereo, engine::RenderFrameParameters const* parameters);
};
}
