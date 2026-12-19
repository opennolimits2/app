#pragma once

#include "engine/gui/gui_window.hpp"
#include "nolimits/editor_construction.hpp"

#include <cstdint>

namespace nolimits {

using EditorEventHandler = bool (Editor::*)(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
}
