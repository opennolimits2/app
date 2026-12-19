#include "engine/shader_source.hpp"

#include "engine/high_level_shader_description.hpp"
#include "engine/material_shader.hpp"

namespace engine {
bool ShaderSource::load(JobState& job, FilePath const& file) {
    path.assign(file);
    return load_text_file(job, file, text, true);
}
}
