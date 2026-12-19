#pragma once

#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <functional>

namespace nolimits {

struct CreationMeshBuilder;
struct Track;

struct RailSweepOutput {
    std::function<void(engine::Matrix4x3rm<float>&, bool, bool)> observer;

    void notify_observer(engine::Matrix4x3rm<float>& frame, bool at_start, bool at_end);
};

}
