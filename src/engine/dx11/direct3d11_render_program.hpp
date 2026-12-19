#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/dx11/direct3d11_shader_proxy.hpp"
#include "engine/environment_parameters.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/matrix_state.hpp"
#include "engine/native_draw_program.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::dx11 {

struct Direct3D11BlendStateSingleton;
struct Direct3D11SharedSamplerState;
struct SharedDirect3D11InputLayout;

struct Direct3D11RenderProgram : NativeDrawProgram {
    static constexpr std::size_t VERTEX_STAGE = 0;
    static constexpr std::size_t PIXEL_STAGE = 1;

    struct SamplerBinding {
        std::uint32_t slot = 0;
        Direct3D11SharedSamplerState const* sampler = nullptr;

        bool operator==(SamplerBinding const&) const = default;
    };

    struct StateConstant {
        lowlevelshader::ProgramParameterBinding binding{};
        std::int32_t first = 0;
        std::int32_t count = 0;

        bool operator==(StateConstant const&) const = default;
    };

    struct LocalConstant {
        lowlevelshader::ProgramParameterBinding binding{};
        std::int32_t destination = 0;

        bool operator==(LocalConstant const&) const = default;
    };

    struct EnvironmentConstant {
        std::uint32_t state = 0;
        std::int32_t destination = 0;
        EnvironmentParameters parameters;

        bool operator==(EnvironmentConstant const&) const = default;
    };

    struct StageConstants {
        std::int32_t buffer_index = -1;
        std::int32_t vector_count = 0;
        std::vector<EnvironmentConstant> pass_environment;
        std::vector<LocalConstant> object_locals;
        std::vector<EnvironmentConstant> object_environment;

        bool operator==(StageConstants const&) const = default;
    };

    D3D11_COMPARISON_FUNC depth_function = D3D11_COMPARISON_LESS_EQUAL;
    bool instanced = false;
    std::vector<SamplerBinding> samplers;
    Direct3D11BlendStateSingleton const* blend_state = nullptr;
    SharedDirect3D11InputLayout const* input_layout = nullptr;
    Direct3D11ShaderProxy<ID3D11VertexShader>* vertex_shader = nullptr;
    Direct3D11ShaderProxy<ID3D11PixelShader>* pixel_shader = nullptr;
    MatrixStateBit state_matrix_request{};
    std::vector<StateConstant> state_constants;
    MatrixStateBit object_matrix_request{};
    std::array<StageConstants, 2> stages;

    bool equals(NativeDrawProgram const& other) const override;
};

}
