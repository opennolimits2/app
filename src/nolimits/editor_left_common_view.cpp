#include "nolimits/editor_left_common_view.hpp"

#include "nolimits/common_view.hpp"
#include "nolimits/orthogonal_common_view.hpp"
#include "nolimits/play_view.hpp"

namespace nolimits {
EditorLeftCommonView::EditorLeftCommonView() : OrthogonalCommonView(4, {.x = -768.2f, .y = 0, .z = 0}) {
    panning_allowed = true;
}

char const* EditorLeftCommonView::name() const {
    return "Left";
}
}
