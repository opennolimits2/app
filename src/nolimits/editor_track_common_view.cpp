#include "nolimits/editor_track_common_view.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
EditorTrackCommonView::EditorTrackCommonView() : PerspectiveCommonView(4) {
    track_view = std::make_unique<TrackView>();
    view_controller = std::make_unique<PlayViewController>();
    view_controller->set_view(track_view.get(), PlayViewType::track, std::int32_t{0}, nullptr);
    controller = view_controller.get();
}

EditorTrackCommonView::~EditorTrackCommonView() {
    controller = nullptr;
    view_controller->current_view = nullptr;
    view_controller->next_view = nullptr;
}

char const* EditorTrackCommonView::name() const {
    return "Track";
}
}
