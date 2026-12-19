#pragma once

#include "nolimits/editor_back_common_view.hpp"
#include "nolimits/editor_front_common_view.hpp"
#include "nolimits/editor_left_common_view.hpp"
#include "nolimits/editor_right_common_view.hpp"
#include "nolimits/editor_top_common_view.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/editor_track_common_view.hpp"
#include "nolimits/editor_perspective_common_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/edit_view_draw_options.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/edit_view_frame.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct FrustumQuery;
struct RefObject;
struct FrameBuffer;
}

namespace engine::gui {
struct ButtonView;
struct CheckBoxView;
struct ComboBoxView;
struct GuiRenderer;
struct Graphics;
struct TextFieldView;
}

namespace nolimits {
enum class GestureAction {
    zoom_in = 0,
    zoom_out = 1,
    zoom_amount = 2,
};

struct EditorViewMode {
    EditorViewType mode = EditorViewType::top;
    SplineViewMode spline_view_mode = SplineViewMode::none;
    bool grid = false;
    bool snap = false;
    bool local = false;
};

struct EditView : engine::gui::View {
    explicit EditView(std::int32_t view_index);
    ~EditView() override;

    void paint(engine::gui::Graphics* graphics) override;
    void size_changed(engine::gui::Size const* size) override;
    void render(engine::gui::GuiRenderer* gui_renderer) override;
    void update(std::int32_t time, float delta) override;

    engine::IntrusivePointer<EditViewFrame> frame_view;
    engine::IntrusivePointer<engine::gui::View> content_view;
    engine::IntrusivePointer<engine::gui::View> scroll_view;
    engine::IntrusivePointer<engine::gui::ComboBoxView> view_mode_combo_box;
    engine::IntrusivePointer<engine::gui::TextFieldView> snap_distance_field;
    engine::IntrusivePointer<engine::gui::TextFieldView> snap_angle_field;
    engine::IntrusivePointer<engine::gui::View> snap_distance_unit_label;
    engine::IntrusivePointer<engine::gui::View> snap_angle_unit_label;
    engine::IntrusivePointer<engine::gui::CheckBoxView> snap_check_box;
    engine::IntrusivePointer<engine::gui::CheckBoxView> local_check_box;
    engine::IntrusivePointer<engine::gui::ButtonView> display_button;
    engine::IntrusivePointer<engine::gui::View> reset_view_button;
    engine::IntrusivePointer<engine::gui::ComboBoxView> spline_view_mode_combo_box;
    engine::IntrusivePointer<engine::gui::View> field_of_view_label;
    engine::IntrusivePointer<engine::gui::View> field_of_view_slider;
    CommonView* active_view = nullptr;
    EditorTopCommonView top_view;
    EditorFrontCommonView front_view;
    EditorBackCommonView back_view;
    EditorLeftCommonView left_view;
    EditorRightCommonView right_view;
    EditorPerspectiveCommonView perspective_view;
    EditorTrackCommonView track_common_view;
    std::uint32_t variant_mask = 0;
    std::uint32_t shortcut_mask = 0;
    std::uint32_t shortcut_extra = 0;
    EditViewDrawOptions draw_options;
    bool enabled = false;
    engine::IntrusivePointer<engine::FrameBuffer> offscreen_frame_buffer;
    std::int32_t row_height = 0;
    engine::gui::Point drag_anchor;
    float field_of_view = 0;
    std::int32_t index = 0;
    bool dragging = false;
    bool dragged = false;
    bool invalidated = false;
    EditorViewMode view_mode;

    void invalidate_content();
    void set_local(bool value, bool updates_check_box);
    void update_layer_mask();
    void layout_controls();
    void refresh_layout();
    bool pick_ray(float x, float y, engine::Vector3<float>& origin, engine::Vector3<float>& direction) const;
    void set_field_of_view(float value);
    void zoom_in(float amount, engine::gui::Point const* anchor);
    void zoom_out(float amount, engine::gui::Point const* anchor);
    bool zoom_orthogonal(float factor, engine::gui::Point const* anchor);
    void pan_orthogonal(engine::Vector2<float> const& pixels, bool smoothed);
    bool reset_view();
    bool handle_mouse_wheel(engine::gui::WheelMotion const* motion, engine::gui::Point const* anchor);
    bool handle_gesture(GestureAction action, float amount, engine::gui::Point const* anchor);
    bool handle_mouse_button(engine::MouseButton button, engine::gui::ButtonAction state, engine::gui::Point const* point, engine::KeyModifier const* modifiers);
    void update_field_of_view_slider();

    CommonView* common_view(EditorViewType type) {
        std::array<CommonView*, 7> const views = {&top_view, &front_view, &back_view, &left_view, &right_view, &perspective_view, &track_common_view};
        return views[static_cast<std::size_t>(type)];
    }
    void update_track_camera();
    void present_offscreen(engine::RendererContext* context, engine::FrameBuffer* target, engine::gui::Point const* position, engine::gui::Size const* size);
    bool build_pick_region(engine::FrustumQuery* region, engine::gui::Point const* point) const;
    bool query_pick_region(engine::FrustumQuery* region, engine::gui::Point const* point, bool* object_found) const;

private:
    static void anchor(engine::gui::View& view, std::int32_t x);
    void place_in_row(engine::gui::View& view, std::int32_t x, std::int32_t width) const;
    OrthogonalCommonView* active_orthogonal_view() const;
    bool pointer_offset(engine::gui::Point const& point, engine::Vector2<float>& offset) const;
    void navigation_changed();
};

}
