#pragma once

#include "engine/background_job.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

namespace nolimits {
struct Park;

struct DetectNearestCoasterRunnable : engine::BackgroundJob {
    Park* park = nullptr;
    engine::IntrusivePointer<engine::RefObject> nearest_coaster;
    engine::Vector3<float> position = {};
    bool finished_flag = false;

    explicit DetectNearestCoasterRunnable(Park* owner);
    ~DetectNearestCoasterRunnable() override;
    void run() override;
};
}
