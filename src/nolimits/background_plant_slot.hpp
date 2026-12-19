#pragma once

#include "engine/file_path.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/vector.hpp"
#include "nolimits/environment.hpp"

#include <array>
#include <string>

namespace nolimits {
struct BackgroundPlantSlot {
    std::string description;
    engine::FilePath preview;
    engine::FilePath texture;
    float height = 0;
    float width = 0;
    float trunk_sink = 0;
    bool allow_triangles = false;
    bool allow_mirror = false;

    void reset();
    bool load(engine::JobState& job, engine::FilePath const& path);
};
}
