#include "nolimits/editor_front_common_view.hpp"

#include "nolimits/common_view.hpp"
#include "nolimits/orthogonal_common_view.hpp"
#include "nolimits/play_view.hpp"

namespace nolimits {
EditorFrontCommonView::EditorFrontCommonView() : OrthogonalCommonView(4, {.x = 0, .y = 0, .z = 768.2f}) {
    panning_allowed = true;
}

char const* EditorFrontCommonView::name() const {
    return "Front";
}
}
