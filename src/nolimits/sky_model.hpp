#pragma once

#include "engine/background_job.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {

struct JobState;
struct Material;
struct RendererContext;
struct Shader;
struct ShaderProgram;
struct Texture;
struct ViewState;

}

namespace nolimits {

inline constexpr std::size_t SUN_SPECTRUM_SAMPLES = 91;
inline constexpr std::size_t MIE_PHASE_SOURCE_COUNT = 1800;

using SunSpectrum = std::array<double, SUN_SPECTRUM_SAMPLES>;

inline constexpr std::size_t SKY_SPECTRUM_SAMPLES = 101;

using SkySpectrum = std::array<double, SKY_SPECTRUM_SAMPLES>;

struct SkyAmbientSample {
    engine::Vector3<float> color;
    float alpha = 0.0f;
};

struct DynamicSkyboxComputation;
struct Park;

enum class DynamicSkyboxState {
    idle,
    job_started,
    waiting_for_job,
    publish_face_0,
    publish_face_1,
    publish_face_2,
    publish_face_3,
    publish_face_4,
    publish_face_5,
    sky_changed,
};

}
