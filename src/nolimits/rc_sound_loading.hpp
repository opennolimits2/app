#pragma once

#include "nolimits/rc_sound_layer.hpp"

#include <cstdint>
#include <memory>

namespace engine {

struct FilePath;
struct JobState;

}

namespace nolimits {

struct RCSound;

void sound_path_with_extension(engine::FilePath const* path, engine::FilePath* result);

}
