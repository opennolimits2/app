#include "engine/gui/gui.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/progress_view.hpp"
#include "engine/system.hpp"

namespace engine::gui {

IntrusivePointer<ProgressView> create_progress_view(bool option) {
    return IntrusivePointer<ProgressView>{new ProgressView(option)};
}

}
