#pragma once

#include "engine/gui/border_view.hpp"

namespace engine::gui {
struct ComboBoxBorderView : BorderView {
    char const* skin_class_name() const override;
};
}
