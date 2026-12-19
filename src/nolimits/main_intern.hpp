#pragma once

#include "engine/entity.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/gui/system_cursor.hpp"
#include "nolimits/terrain.hpp"
#include "engine/tick_entity_data.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {

struct JobState;
struct Shader;

}

namespace nolimits {

struct Main;

std::shared_ptr<engine::Shader> const* require_shader(std::shared_ptr<engine::Shader> const* shader);

engine::Vector4<float> water_clip_plane(Terrain const* terrain);
engine::Vector4<float> water_reflection_clip_plane(Terrain const* terrain, bool above_water);

}
