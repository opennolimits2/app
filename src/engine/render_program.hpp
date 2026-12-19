#pragma once

#include "engine/environment_parameters.hpp"
#include "engine/texture_flag.hpp"
#include "engine/matrix_state.hpp"
#include "engine/native_draw_command.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <variant>
#include <vector>

namespace engine {

namespace lowlevelshader {
enum class ProgramParameterBinding : std::int32_t;
}

struct Texture;

struct DisableDepthWritesCommand {
    bool operator==(DisableDepthWritesCommand const&) const = default;
};

struct StencilCommand {
    std::uint32_t function = 0;
    std::int32_t reference = 0;
    std::int32_t mask = 0;
    std::uint32_t fail = 0;
    std::uint32_t depth_fail = 0;
    std::uint32_t depth_pass = 0;

    bool operator==(StencilCommand const&) const = default;
};

struct PolygonOffsetCommand {
    bool operator==(PolygonOffsetCommand const&) const = default;
};

struct DisableCullingCommand {
    bool operator==(DisableCullingCommand const&) const = default;
};

struct LightCommand {
    Vector3<float> direction;
    Vector4<float> color;

    bool operator==(LightCommand const&) const = default;
};

struct SunLightCommand {
    Vector3<float> direction;

    bool operator==(SunLightCommand const&) const = default;
};

struct SamplerCommand {
    std::uint32_t unit = 0;
    std::uint32_t sampler_name = 0;

    bool operator==(SamplerCommand const&) const = default;
};

struct TextureCommand {
    std::uint32_t unit = 0;
    Texture const* texture = nullptr;
    bool with_sampler = false;

    bool operator==(TextureCommand const&) const = default;
};

struct TextureSlotCommand {
    std::uint32_t unit = 0;
    std::uint32_t slot = 0;
    bool with_sampler = false;

    bool operator==(TextureSlotCommand const&) const = default;
};

struct BlendFunctionCommand {
    std::uint32_t source = 0;
    std::uint32_t destination = 0;

    bool operator==(BlendFunctionCommand const&) const = default;
};

struct AlphaBlendCommand {
    bool operator==(AlphaBlendCommand const&) const = default;
};

struct AdditiveBlendCommand {
    bool operator==(AdditiveBlendCommand const&) const = default;
};

struct MultiplicativeBlendCommand {
    bool operator==(MultiplicativeBlendCommand const&) const = default;
};

struct AdditiveAlphaBlendCommand {
    bool operator==(AdditiveAlphaBlendCommand const&) const = default;
};

struct PremultipliedBlendCommand {
    bool operator==(PremultipliedBlendCommand const&) const = default;
};

struct AlphaToCoverageCommand {
    bool operator==(AlphaToCoverageCommand const&) const = default;
};

using PassCommand = std::variant<DisableDepthWritesCommand, StencilCommand, PolygonOffsetCommand, DisableCullingCommand, LightCommand, SunLightCommand,
                                 SamplerCommand, TextureCommand, TextureSlotCommand, BlendFunctionCommand, AlphaBlendCommand, AdditiveBlendCommand,
                                 MultiplicativeBlendCommand, AdditiveAlphaBlendCommand, PremultipliedBlendCommand, AlphaToCoverageCommand>;

struct UniformArrayBinding {
    std::uint32_t array = 0;
    std::int32_t location = 0;
    std::int32_t total_vector_count = 0;
    std::int32_t linked_vector_count = 0;

    bool operator==(UniformArrayBinding const&) const = default;
};

struct StateUniformParameter {
    lowlevelshader::ProgramParameterBinding state{};
    std::uint32_t register_index = 0;
    std::uint32_t register_count = 0;

    bool operator==(StateUniformParameter const&) const = default;
};

struct UniformArrayItem {
    lowlevelshader::ProgramParameterBinding type{};
    std::int32_t destination = 0;
    std::int32_t parameter = 0;

    bool operator==(UniformArrayItem const&) const = default;
};

struct UniformArrayState {
    std::int32_t destination = 0;
    std::uint32_t state = 0;
    EnvironmentParameters parameters;

    bool operator==(UniformArrayState const&) const = default;
};

struct UniformArrayGroup {
    std::uint32_t array = 0;
    std::vector<UniformArrayItem> items;
    std::vector<UniformArrayState> states;

    bool operator==(UniformArrayGroup const&) const = default;
};

struct UniformLocationState {
    std::int32_t location = 0;
    std::uint32_t state = 0;
    EnvironmentParameters parameters;

    bool operator==(UniformLocationState const&) const = default;
};

struct EnvironmentUniforms {
    std::vector<UniformArrayGroup> groups;
    std::vector<UniformLocationState> locations;

    bool operator==(EnvironmentUniforms const&) const = default;
};

struct DrawCommand {
    std::uint32_t depth_function = 0;
    std::int32_t color_attachment_count = 0;
    std::uint32_t color_mask_bits = 0;
    std::uint32_t program_name = 0;
    std::vector<UniformArrayBinding> uniform_arrays;
    MatrixStateBit state_matrix_request{};
    std::vector<StateUniformParameter> state_parameters;
    EnvironmentUniforms pass_uniforms;
    MatrixStateBit object_matrix_request{};
    EnvironmentUniforms object_uniforms;

    bool operator==(DrawCommand const&) const = default;
};

struct EntityParametersCommand {
    std::uint32_t first = 0;
    std::uint32_t count = 0;
    std::uint32_t array = 0;
    std::int32_t destination = 0;

    bool operator==(EntityParametersCommand const&) const = default;
};

struct FadeCommand {
    std::uint32_t array = 0;
    std::int32_t destination = 0;

    bool operator==(FadeCommand const&) const = default;
};

struct EntityTextureCommand {
    std::uint32_t unit = 0;
    bool with_sampler = false;
    std::uint32_t value = 0;
    TextureFlag flags = {};

    bool operator==(EntityTextureCommand const&) const = default;
};

struct AnimatedTextureCommand {
    std::uint32_t unit = 0;
    bool with_sampler = false;
    float frequency = 0;
    std::vector<Texture const*> textures;

    bool operator==(AnimatedTextureCommand const&) const = default;
};

struct EntityVideoTextureCommand {
    std::uint32_t unit = 0;
    bool with_sampler = false;
    std::uint32_t value = 0;

    bool operator==(EntityVideoTextureCommand const&) const = default;
};

struct ObjectTextureCommand {
    std::uint32_t unit = 0;
    bool with_sampler = false;

    bool operator==(ObjectTextureCommand const&) const = default;
};

using QueueCommand =
    std::variant<EntityParametersCommand, FadeCommand, EntityTextureCommand, AnimatedTextureCommand, EntityVideoTextureCommand, ObjectTextureCommand>;

struct RenderProgram {
    std::vector<PassCommand> pass_commands;
    DrawCommand draw;
    std::vector<QueueCommand> queue_commands;
    NativeDrawCommand native_draw;

    bool operator==(RenderProgram const&) const = default;
};

}
