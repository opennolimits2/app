#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <vector>

namespace engine {
struct Entity;
struct JobState;
struct XMLTagElement;
}

namespace nolimits {
struct PathTable;

enum class SlotDecalMode {
    planar,
    mesh,
    projected,
};

struct SlotDecal {
    engine::FilePath texture;
    engine::FilePath mesh;
    engine::Matrix4x3rm<float> transform = engine::Matrix4x3rm<float>::identity();
    float width = 0;
    float height = 0;
    float depth = 0;
    float alpha = 1.0f;
    float maximum_distance = 1000.0f;
    bool uncompressed = false;
    bool diffuse_decal_mode = false;
    bool keep_texture_aspect = true;
    bool debug_box = false;
    bool default_maximum_distance = true;
    SlotDecalMode mode = SlotDecalMode::planar;

    bool read(engine::XMLTagElement const* tag, engine::FilePath const& directory);
    static void read_all(engine::XMLTagElement const* parent, engine::FilePath const& directory, std::vector<SlotDecal>& decals);
    void set_frame(engine::Vector3<float> const& origin, engine::Vector3<float> const& first_axis, engine::Vector3<float> const& second_axis,
                   engine::Vector3<float> const& third_axis, float extent);
    engine::IntrusivePointer<engine::Entity> build_attachment_entity(engine::JobState* job_state, PathTable* table, engine::FilePath const* base_directory) const;
};
}
