#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine::gui {
struct GuiMaterialPass;
}

namespace engine {
struct JobState;

struct SamplePatternTable {
    std::array<std::array<Vector2<float>, 4>, 21> quads;

    static SamplePatternTable& instance();
};


void fill_sample_pattern_table();
std::shared_ptr<gui::GuiMaterialPass>& engine_shared_object();
bool accept_engine_creation_parameters(gui::GuiMaterialPass const* shared_object, JobState const* job);
}
