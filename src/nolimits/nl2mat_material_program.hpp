#pragma once

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"

namespace engine {

struct ShaderProgram;

}

namespace nolimits {

void initialize_material_program(engine::ShaderProgram* program, engine::FilePath const* path);

}
