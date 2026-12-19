#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "nolimits/beam_node_type.hpp"
#include "nolimits/instance_placement_mode.hpp"
#include "nolimits/section.hpp"
#include "nolimits/support_handle_type.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/used_pack.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/path_data.hpp"
#include "nolimits/script_settings.hpp"
#include "nolimits/version_number.hpp"
#include "nolimits/water_texture_settings.hpp"
#include "nolimits/beam_node.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {

struct NLSection;
struct SupportHandle;

using engine::ChunkedFileChunk;
using engine::ChunkedFileChunkOwner;
using engine::FilePath;
using engine::PackedColor;

struct FreeNode {
    engine::Vector3<float> position;
    std::uint32_t flags = 0;
};

struct FooterNode {
    engine::Vector3<float> position;
    float rotation = 0;
    float height_offset = 0;
    std::uint32_t base_type = 0;
    std::uint32_t connection_type = 0;
    std::uint32_t flags = 0;
    PackedColor color;
};

struct BeamMarker {
    float position = 0;
    BeamNodeType type = BeamNodeType::standard_node;
};

struct Beam {
    BeamNode start;
    BeamNode end;
    std::uint32_t beam_type = 0;
    engine::Vector2<float> size;
    float roll = 0;
    float offset_x = 0;
    float start_height_offset = 0;
    float end_height_offset = 0;
    float start_extension = 0;
    float end_extension = 0;
    std::uint32_t flags = 0;
    PackedColor color;
    std::vector<BeamMarker> markers;
};

struct CustomTrackVertex {
    engine::Vector4<double> position;
    bool locked = false;
    bool strict = false;
};

struct SceneryObject {
    FilePath path;
    bool expanded = false;
};

struct SceneryInstance {
    std::string name;
    std::uint32_t object_index = 0;
    engine::Vector3<float> position;
    engine::Vector3<float> rotation;
    engine::Vector3<float> scale;
    std::array<PackedColor, 8> colors;
    std::array<bool, 8> colors_enabled;
    bool keep_uniform_scale = false;
    bool dims_tunnel = false;
    bool locked = false;
    InstancePlacementMode placement_mode = InstancePlacementMode::scene_object_default;
};

struct TerrainChunkCell {
    std::uint16_t height = 0;
    std::uint32_t layer_weights = 0;
};

enum class ChunkClass {
    style_option,
    file_scripts,
    script,
    special_track,
    supports,
    train,
    extra_data,
    custom_friction,
    custom_track,
    free_nodes,
    footer_nodes,
    beams,
    prefab_table,
    roll_point,
    separator_point,
    four_d_parameter_point,
    track_trigger_point,
    support_rail_node_point,
    segment,
    section,
    support_prefab_parameter,
    transfer_table,
    tilt_track,
    switch_track,
    brake,
    transport,
    station,
    lift,
    storage,
    control_panel_object_name,
    script_parameter,
    additional1_scenery_info,
    additional2_scenery_info,
    user_texture_scenery_info,
    car,
    individual_car_setup,
};

}
