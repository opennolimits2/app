#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/orthogonal_common_view.hpp"

#include <cstdint>

namespace engine {
struct RendererContext;
}

namespace nolimits {
struct EditorGridRenderer;

struct EditorTopCommonView : OrthogonalCommonView {
    EditorTopCommonView();

    void update(engine::gui::Rect const& viewport) override;
    char const* name() const override;
    void draw_grid(engine::RendererContext* context, EditorGridRenderer* grid, engine::ViewState const* grid_view_state, std::int32_t width,
                   std::int32_t height, float unit_scale) override;
    engine::Vector2<float> world_half_extent() const override;
    engine::Vector2<float> plane_point(engine::Vector3<float> const& point) const override;
    void set_plane_center(engine::Vector2<float> const& point) override;
};
}
