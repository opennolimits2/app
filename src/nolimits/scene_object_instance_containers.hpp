#pragma once

#include "nolimits/scene_object_instance.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {

void set_requested_render_layers(engine::GameObject* object, std::uint32_t layers, engine::EntityMessageDelegateInterface* delegate);

}
