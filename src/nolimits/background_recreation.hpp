#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/ref_object.hpp"
#include "engine/scene_model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct FilePath;
struct GameObject;
struct JobState;
struct Bitmap;
struct Material;
}

namespace nolimits {
struct Background;
struct WaterTextureSettings;

enum class EncodeNormalMode {
    luminance_alpha,
    red_green,
};

void apply_water_material(engine::JobState* job, engine::Material* material, WaterTextureSettings const* parameters);
void extend_background_view_distance(float* background_boundary, engine::GameObject const* object, bool include_children);
}
