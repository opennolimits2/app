#pragma once

#include "engine/renderer.hpp"

#include <cstdint>

namespace nolimits {

inline bool head_mounted_frame_pending = false;
bool& head_mounted_frame_asynchronous();
bool& head_mounted_frame_begun();
void submit_head_mounted_frame(engine::VirtualRealityDevice* display);
bool begin_head_mounted_frame(engine::VirtualRealityDevice* display);

}
