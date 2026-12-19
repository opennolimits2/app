#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_event_callback.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/editor.hpp"

#include <cstdint>
#include <memory>

namespace engine {

struct Shader;

}

namespace engine::gui {

struct MenuItemMenu;

}

namespace nolimits {

std::shared_ptr<engine::Shader> create_editor_first_shader(engine::JobState* job);
std::shared_ptr<engine::Shader> create_editor_second_shader(engine::JobState* job);
std::shared_ptr<engine::Shader> create_editor_overlay_shader(engine::JobState* job);


}
