#pragma once

#include "engine/color.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/pseudo_number_generator_mt19937.hpp"
#include "engine/vector.hpp"
#include "nolimits/background.hpp"
#include "nolimits/background_generator.hpp"
#include "nolimits/background_plant_slot.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct Material;
}

namespace nolimits {
struct BackgroundPlantPlacement {
    engine::Vector3<float> position;
    float collision_radius;
    float height;
    float half_width;
    float billboard_distance_squared;
    float sink;
    std::int32_t layer_index;
    engine::PackedColor color;
    engine::Vector2<float> coordinates;
    bool allow_triangles;
    bool allow_mirror;

    bool overlaps(BackgroundPlantPlacement const& other) const;
    void add_background_plant(std::int32_t model_count, engine::Model* const* models, engine::RefObject* material) const;

private:
    void set_vertex(engine::Matrix4x4<float> const& matrix, engine::Vertex& vertex, engine::Vector3<float> corner_position,
                    engine::Vector2<float> corner_coordinates) const;
};

}
