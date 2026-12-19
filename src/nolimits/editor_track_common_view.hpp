#pragma once

#include "nolimits/perspective_common_view.hpp"
#include "nolimits/play_view_controller.hpp"
#include "nolimits/track_view.hpp"

#include <memory>

namespace nolimits {
struct EditorTrackCommonView : PerspectiveCommonView {
    std::unique_ptr<TrackView> track_view;
    std::unique_ptr<PlayViewController> view_controller;

    EditorTrackCommonView();
    ~EditorTrackCommonView() override;

    char const* name() const override;
};
}
