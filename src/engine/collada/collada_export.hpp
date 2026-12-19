#pragma once

#include "engine/flags.hpp"
#include "engine/scene_model_loading.hpp"

#include <cstdint>

namespace engine {

struct File;
struct JobState;
struct Model;

enum class ColladaExportAttribute {
    color = 1u << 0,
    second_texture_coordinates = 1u << 8,
};

}

template <>
inline constexpr bool is_flag_enum<engine::ColladaExportAttribute> = true;
