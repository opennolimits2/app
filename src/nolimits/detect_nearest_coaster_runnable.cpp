#include "nolimits/detect_nearest_coaster_runnable.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/engine_initialization.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"

namespace nolimits {
DetectNearestCoasterRunnable::~DetectNearestCoasterRunnable() = default;

void DetectNearestCoasterRunnable::run() {
    nearest_coaster = park->find_nearest_coaster(&position, -1.0f, true, 0, true, nullptr);
}

DetectNearestCoasterRunnable::DetectNearestCoasterRunnable(Park* owner) : park(owner) {}
}
