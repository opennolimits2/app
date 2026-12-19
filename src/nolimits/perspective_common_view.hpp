#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/common_view.hpp"

#include <cstdint>

namespace nolimits {
struct PlayViewController;

struct PerspectiveCommonView : CommonView {
    PlayViewController* controller = nullptr;
    float field_of_view = 60.0f;

    explicit PerspectiveCommonView(std::uint16_t mode);

    engine::Vector3<float> camera_position() const override;
    void update(engine::gui::Rect const& viewport) override;
    char const* name() const override;
    void layout(engine::gui::Size const& available, engine::gui::Size& size, engine::gui::Point& scroll) override;
    void plane_corners(engine::Vector3<float> const& position, float half_width, float half_height, float rotation,
                       engine::Vector3<float>* corners) const override;
    void place_camera(engine::Vector3<float> const* position, engine::Vector3<float> const* direction, engine::Vector3<float> const* up) override;
    bool move(float time_step, bool enabled) override;
    void set_field_of_view(float value) override;
    bool set_zoom(float value) override;
    void rotate(float yaw_delta, float pitch_delta);
};
}
