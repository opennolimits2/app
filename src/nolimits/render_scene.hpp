#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/view_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct VirtualRealityDevice;
struct MainView;
struct RefObject;
struct RenderFrameParameters;

}

namespace nolimits {

struct FrameAverager;
struct MainCommandQueue;
struct MainMenuHolder;
struct Play;
struct PlayViews;

void prepare_scene_frame();
void update_play_view_camera(float aspect, FrameAverager* averager, PlayViews* views, engine::RenderFrameParameters* parameters,
                             engine::gui::Size const* size, engine::gui::Size const* render_size, engine::StereoViewSetup* setup,
                             engine::ViewState* view_state);
void apply_render_frame_parameters(engine::RenderFrameParameters const& parameters, engine::gui::Rect const& rectangle, engine::ViewState& view_state);

}
