#pragma once

#include "engine/file_path.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct SoundLayer;

struct EngineInitParameters {
    static EngineInitParameters& instance();

    std::string application_name;
    std::string application_identifier;
    FilePath application_directory;
    std::string fatal_error_title = "Fatal Error";
    std::uint32_t version = 0x01000000;
    std::vector<std::string> const* arguments = nullptr;
    float minimum_octree_node_extent = 100.0f;
    Vector3<float> world_half_extents{.x = 1000.0f, .y = 1000.0f, .z = 1000.0f};
    float clipped_view_distance = 50.0f;
    bool sound_layer_enabled = true;
    bool developer_mode = false;
    std::int32_t vertex_cache_size = 0;
};

std::int32_t initialize_engine(EngineInitParameters const* parameters);
std::int32_t start_engine(EngineInitParameters const* parameters);
}
