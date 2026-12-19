#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/high_level_shader_description.hpp"

#include <cstdint>
#include <string>

namespace engine::dx11 {

struct Direct3D11ShaderCompileRequest {
    static constexpr std::uint32_t STRICTNESS = 0x1;
    static constexpr std::uint32_t IEEE_STRICTNESS = 0x2;
    static constexpr std::uint32_t DISASSEMBLY = 0x4;
    static constexpr std::uint32_t DEBUG = 0x8;
    static constexpr std::uint32_t NO_OPTIMIZATION = 0x80;
    static constexpr std::uint32_t REFLECTION = 0x200;
    static constexpr std::uint32_t WARNINGS = 0x400;

    std::string source;
    std::string entry;
    std::uint32_t flags = 0;
    HighLevelShaderLanguage target = HighLevelShaderLanguage::hlsl_4_0;

    UINT compile_flags() const;
};

}
