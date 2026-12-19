#pragma once

#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/environment_background_layer.hpp"
#include "nolimits/environment_cloud_layer.hpp"
#include "nolimits/environment_river.hpp"
#include "nolimits/script_collection.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct ShaderProgram;
struct XMLTagElement;

}

namespace nolimits {

struct EnvironmentObject {
    engine::FilePath path;
    std::array<float, 4> placement = {};
    bool auto_height = false;
};

struct EnvironmentBackgroundPlant {
    engine::FilePath path;
    float intensity = 0;
};

struct Environment {
    engine::FilePath file_path;
    std::string description;
    engine::FilePath preview_path;
    std::vector<EnvironmentObject> objects;
    std::vector<EnvironmentBackgroundLayer> background_layers;
    std::vector<EnvironmentRiver> rivers;
    engine::FilePath skybox_up;
    engine::FilePath skybox_down;
    engine::FilePath skybox_north;
    engine::FilePath skybox_south;
    engine::FilePath skybox_west;
    engine::FilePath skybox_east;
    ScriptCollection scripts;
    std::array<EnvironmentBackgroundPlant, 3> background_plants;
    std::array<EnvironmentCloudLayer, 2> cloud_layers;
    std::uint32_t sun_diffuse_color = 0;
    std::uint32_t sun_ambient_color = 0;
    float sun_azimuth = 0;
    float sun_elevation = 0;
    float moon_azimuth = 0;
    float moon_elevation = 0;
    float moon_state = 0;
    float moon_intensity = 0;
    float moon_rotation = 0;
    std::uint32_t fog_color = 0;
    float fog_density = 0;
    float latitude = 0;
    float longitude = 0;
    std::uint8_t month = 1;
    std::uint8_t day = 1;
    std::uint8_t hours = 0;
    std::uint8_t minutes = 0;
    float dynamic_cloud_coverage = 0;
    float rain_intensity = 0;
    float snow_intensity = 0;
    float wind_azimuth = 0;
    float wind_speed = 0;
    float overcast_intensity = 0;
    float thunder_intensity = 0;
    float background_min_height = 0;
    float background_max_height = 0;
    float background_perlin_size = 0;
    float background_perlin_persistence = 0;
    float background_perlin_offset_x = 0;
    float background_perlin_offset_z = 0;
    float background_inner_fade_slope = 0;
    float background_outer_fade_slope = 0;
    bool skybox_upper_half = false;
    bool skybox_up_down_rotated = false;
    bool moon_render = false;
    bool sun_render = false;
    bool dynamic_clouds = false;
    bool weather_enabled = false;
    bool generated_background = false;
    bool dynamic_sky = false;
    bool dynamic_sky_upper_half = false;

    Environment();
    void assign(Environment const& other);
    void reset_to_defaults();
    bool load(engine::JobState& job, engine::FilePath const& path);
    bool save(engine::JobState& job, engine::FilePath const& path);
    bool has_skybox_faces() const;
    std::array<engine::FilePath const*, 6> skybox_faces() const;
};

}
