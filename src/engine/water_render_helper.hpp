#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "engine/view_level_of_detail.hpp"

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

namespace engine {
struct JobState;
struct MainView;
struct RendererContext;
struct ViewState;

struct WaterRenderHelper {
    std::unique_ptr<MainView> refraction_view;
    std::unique_ptr<MainView> reflection_view;
    gui::Rect viewport;
    Matrix4x3rm<float> identity_matrix = Matrix4x3rm<float>::identity();
    Matrix4x3rm<float> plane_matrix;
    ViewLevelOfDetail level_of_detail = {.distance_bias = 0.0f, .distance_scale = 1.0f, .position = {}, .view_direction = {.x = 0.0f, .y = 0.0f, .z = -1.0f}};
    bool reflection_enabled = false;
    bool refraction_enabled = false;
    std::uint8_t saved_view_mirrored = 1;

    WaterRenderHelper();
    WaterRenderHelper(WaterRenderHelper const&) = delete;
    WaterRenderHelper& operator=(WaterRenderHelper const&) = delete;
    ~WaterRenderHelper();
    bool create_reflection_view();
    bool create_refraction_view();
    bool view_visible(ViewState const* view_state);
    void finish_views(ViewState* view_state);
    void begin_reflection(ViewState* view_state, bool first_eye);
    void end_reflection();
    void begin_refraction(RendererContext* context, ViewState* view_state, bool first_eye);
    void end_refraction(RendererContext* context, ViewState* view_state);
    void set_reflection_view(ViewState* view_state);

private:
    static std::int32_t water_view_side();
    static std::unique_ptr<MainView> create_water_view(JobState& job, std::int32_t side, std::uint16_t flags);
};
}
