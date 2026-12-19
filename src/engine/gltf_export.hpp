#pragma once

#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/gltf_asset.hpp"
#include "engine/scene_model_loading.hpp"

#include <cstdint>

namespace engine {

struct JobState;
struct Model;

enum class GltfExportAttribute : std::uint32_t {
    color = 0x1,
    second_color = 0x100,
    second_texture_coordinates = 0x10000,
};

}

template <>
inline constexpr bool is_flag_enum<engine::GltfExportAttribute> = true;

namespace engine {

GltfAssetReference convert_model_to_gltf(JobState& job, Model* model, GltfExportAttribute attributes);

}
