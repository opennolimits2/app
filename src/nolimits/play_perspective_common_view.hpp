#pragma once

#include "nolimits/perspective_common_view.hpp"

namespace nolimits {

struct PlayPerspectiveCommonView : PerspectiveCommonView {
    PlayPerspectiveCommonView() : PerspectiveCommonView(1) {}
};

}
