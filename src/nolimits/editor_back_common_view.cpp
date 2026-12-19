#include "nolimits/editor_back_common_view.hpp"

#include "nolimits/common_view.hpp"
#include "nolimits/orthogonal_common_view.hpp"
#include "nolimits/play_view.hpp"

namespace nolimits {
EditorBackCommonView::EditorBackCommonView() : OrthogonalCommonView(4, {.x = 0, .y = 0, .z = -768.2f}) {
    panning_allowed = true;
}

char const* EditorBackCommonView::name() const {
    return "Back";
}
}
