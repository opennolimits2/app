#pragma once

#include "nolimits/editor_base_new_dialog.hpp"

namespace nolimits {
struct EditorNewDialog : EditorBaseNewDialog {
    EditorNewDialog();

    char const* title() const override;
    char const* question() const override;
};
}
