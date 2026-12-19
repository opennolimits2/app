#pragma once

#include "engine/shader_program.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <variant>

namespace engine {

struct TreeWindParameters {
    float distance_falloff = 0;
    float swing = 0;

    bool operator==(TreeWindParameters const&) const = default;
};

struct PlantWindParameters {
    float frequency = 0;
    float strength = 0;

    bool operator==(PlantWindParameters const&) const = default;
};

struct EntityColorParameters {
    std::uint32_t color = 0;

    bool operator==(EntityColorParameters const&) const = default;
};

struct EntityParameterRange {
    std::uint32_t first = 0;
    std::uint32_t count = 0;

    bool operator==(EntityParameterRange const&) const = default;
};

struct SineWaveParameters {
    float amplitude = 0;
    float frequency = 0;
    float phase = 0;

    bool operator==(SineWaveParameters const&) const = default;
};

struct RotationParameters {
    float frequency = 0;
    float phase = 0;
    Vector3<float> axis;

    bool operator==(RotationParameters const&) const = default;
};

struct WaveformParameters {
    WaveFunction function = WaveFunction::sine;
    float base = 0;
    float amplitude = 0;
    float phase = 0;
    float frequency = 0;

    bool operator==(WaveformParameters const&) const = default;
    float evaluate(float time) const;
};

struct MoveParameters {
    WaveformParameters wave;
    Vector3<float> direction;

    bool operator==(MoveParameters const&) const = default;
};

struct TextureRotationParameters {
    float speed = 0;

    bool operator==(TextureRotationParameters const&) const = default;
};

struct UserParameter {
    std::int32_t index = 0;

    bool operator==(UserParameter const&) const = default;
};

struct UserParameterRange {
    std::int32_t first = 0;
    std::int32_t count = 0;

    bool operator==(UserParameterRange const&) const = default;
};

using EnvironmentParameters =
    std::variant<std::monostate, TreeWindParameters, PlantWindParameters, EntityColorParameters, EntityParameterRange, SineWaveParameters,
                 RotationParameters, WaveformParameters, MoveParameters, TextureRotationParameters, UserParameter, UserParameterRange>;

template <typename Parameters>
Parameters parameters_or_default(EnvironmentParameters const& parameters) {
    auto const* held = std::get_if<Parameters>(&parameters);
    return held != nullptr ? *held : Parameters{};
}

}
