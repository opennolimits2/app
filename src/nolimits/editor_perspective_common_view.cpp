#include "nolimits/editor_perspective_common_view.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr auto INITIAL_FLY_POSITION = engine::Vector3<float>{.x = 0, .y = 5.0f, .z = 0};
}

EditorPerspectiveCommonView::EditorPerspectiveCommonView() : PerspectiveCommonView(4) {
    fly_view = std::make_unique<EditorFlyView>();
    fly_view->set(INITIAL_FLY_POSITION, 0, 0);
    view_controller = std::make_unique<PlayViewController>();
    view_controller->set_view(fly_view.get(), PlayViewType::editor_fly, std::int32_t{3}, nullptr);
    controller = view_controller.get();
}

EditorPerspectiveCommonView::~EditorPerspectiveCommonView() {
    controller = nullptr;
    view_controller->current_view = nullptr;
    view_controller->next_view = nullptr;
}
}
