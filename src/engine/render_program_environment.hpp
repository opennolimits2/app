#pragma once

#include "engine/env_param.hpp"
#include "engine/environment_state.hpp"
#include "engine/shader_defines.hpp"
#include "engine/temp_c_string.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct TexUnit;

struct TexCoordModifierEnvParams {
    EnvParam rotate;
    EnvParam stretch;
    EnvParam dynamic_scroll;
};

struct DeformVerticesEnvParams {
    EnvParam rotate;
    EnvParam move;
    EnvParam autosprite;
};

}
