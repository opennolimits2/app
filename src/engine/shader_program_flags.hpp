#pragma once

#include "engine/shader_flag.hpp"

namespace engine {
struct ShaderProgramFlags {
    ShaderFlag value{};

    ~ShaderProgramFlags() {}
};
}
