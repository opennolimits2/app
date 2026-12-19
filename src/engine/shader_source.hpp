#pragma once

#include "engine/file_path.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/vector.hpp"

#include <string>

namespace engine {
struct ShaderSource {
    std::string text;
    FilePath path;

    bool load(JobState& job, FilePath const& file);
};
}
