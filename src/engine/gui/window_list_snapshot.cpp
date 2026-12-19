#include "engine/gui/window_list_snapshot.hpp"

#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_window.hpp"

#include <algorithm>
#include <utility>

namespace engine::gui {
WindowListSnapshot::~WindowListSnapshot() {
    auto taken = std::move(list);
    if (taken != nullptr) {
        taken->clear();
        GuiState::instance()->window_list_pool.push_back(std::move(taken));
    }
}
}
