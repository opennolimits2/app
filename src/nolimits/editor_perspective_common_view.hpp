#pragma once

#include "nolimits/editor_fly_view.hpp"
#include "nolimits/perspective_common_view.hpp"
#include "nolimits/play_view_controller.hpp"
#include "nolimits/track_view.hpp"

#include <memory>

namespace nolimits {

struct EditorPerspectiveCommonView : PerspectiveCommonView {
    std::unique_ptr<EditorFlyView> fly_view;
    std::unique_ptr<PlayViewController> view_controller;

    EditorPerspectiveCommonView();
    ~EditorPerspectiveCommonView() override;
};

}
