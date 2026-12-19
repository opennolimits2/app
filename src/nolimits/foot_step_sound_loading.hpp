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

void load_missing_foot_step_sounds(engine::JobState* job);
void release_all_foot_step_sounds();

}
