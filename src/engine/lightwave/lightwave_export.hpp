#pragma once

#include "engine/flags.hpp"
#include "engine/lightwave/lightwave_object.hpp"
#include "engine/lightwave/lightwave_scene.hpp"
#include "engine/lightwave/object_lwo2.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
enum class LightWaveExportFlag {
    vertex_colors = 1u << 0,
    second_uv_map = 1u << 8,
    placeholder_texture = 1u << 16,
};
}

template <>
inline constexpr bool is_flag_enum<engine::LightWaveExportFlag> = true;

namespace engine {
struct File;
struct FilePath;
struct JobState;
struct Model;

struct LightwaveExport {
    std::unique_ptr<lightwave::Object_LWO2> object;
    std::unique_ptr<LightwaveScene> scene;
};

LightwaveExport export_lightwave_model(Model* model, FilePath const& directory, FilePath const& path, LightWaveExportFlag flags, bool* placeholder_texture_used);
bool write_lightwave_object(bool* verbose, JobState& job, lightwave::Object_LWO2* object, File* file);
}
