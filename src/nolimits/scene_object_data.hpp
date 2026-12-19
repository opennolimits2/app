#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/vector.hpp"
#include "nolimits/scene_object_clip.hpp"
#include "nolimits/scene_object_light_source.hpp"
#include "nolimits/scene_object_user_color.hpp"
#include "nolimits/script_collection.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
struct MeshBase;
struct Model;
struct StandardMesh;
}

namespace nolimits {

struct SceneObjectLod {
    engine::FilePath path;
    float distance = 0.0f;
    float fade_distance_factor = 0.3f;
};

struct SceneObjectUserTextureSlot {
    std::string label;
    std::string description;
    engine::FilePath path;
};

struct SceneObjectTopView {
    float angle_limit = 0.0f;
    std::uint16_t view_count = 0;
    bool enabled = false;
};

namespace scene_object_flags {

inline constexpr std::uint32_t AUTOPLANT = 1u << 0;
inline constexpr std::uint32_t world_entity = 1u << 1;
inline constexpr std::uint32_t LOCK_ON_TERRAIN = 1u << 2;
inline constexpr std::uint32_t HIDE_ROTATION = 1u << 3;
inline constexpr std::uint32_t ALLOW_ROTATION = 1u << 4;
inline constexpr std::uint32_t ALLOW_SCALE = 1u << 5;
inline constexpr std::uint32_t CUSTOM_UNIFORM_SCALE = 1u << 6;
inline constexpr std::uint32_t RANDOM_ROTATION_X = 1u << 7;
inline constexpr std::uint32_t RANDOM_ROTATION_Y = 1u << 8;
inline constexpr std::uint32_t RANDOM_ROTATION_Z = 1u << 9;
inline constexpr std::uint32_t RANDOM_SCALE_X = 1u << 10;
inline constexpr std::uint32_t RANDOM_SCALE_Y = 1u << 11;
inline constexpr std::uint32_t RANDOM_SCALE_Z = 1u << 12;
inline constexpr std::uint32_t UNIFORM_RANDOM_SCALE = 1u << 13;
inline constexpr std::uint32_t ADJUST_TERRAIN_SLOPE = 1u << 14;
inline constexpr std::uint32_t use_mesh_origin_as_pivot = 1u << 15;
inline constexpr std::uint32_t FORCE_3DS_SMOOTHING = 1u << 16;
inline constexpr std::uint32_t PLAY_KEYFRAME_LOOP = 1u << 17;
inline constexpr std::uint32_t RANDOM_KEYFRAME_START = 1u << 18;
inline constexpr std::uint32_t skinning = 1u << 23;
inline constexpr std::uint32_t LOD_FADING = 1u << 24;
inline constexpr std::uint32_t LOD_FADING_OUT_DIRECT = 1u << 25;
inline constexpr std::uint32_t PRIVATE_OBJECT = 1u << 27;
inline constexpr std::uint32_t FORCE_UNIFORM_SCALE = 1u << 28;

}

struct SceneObjectData {
    static constexpr std::size_t MAX_LODS = 5;

    std::map<std::string, engine::FilePath> files;
    ScriptCollection scripts;
    engine::FilePath model_path;
    engine::FilePath content_path;
    std::string description;
    std::string default_instance_name;
    std::string unique_identifier;
    engine::FilePath preview_path;
    std::vector<SceneObjectLod> lods;
    std::vector<SceneObjectClip> clips;
    std::vector<SceneObjectLightSource> light_sources;
    std::unique_ptr<SceneObjectTopView> top_view;
    engine::Vector3<float> base_offset;
    engine::Vector3<float> base_scale;
    engine::Vector3<float> base_rotation;
    engine::Vector3<float> random_scale_variation;
    engine::Vector3<float> random_rotation_variation;
    std::vector<SceneObjectUserColor> user_colors;
    std::vector<SceneObjectUserTextureSlot> user_texture_slots;
    std::array<float, 2> reserved_distances;
    float autoplant_spacing_distance = 0.0f;
    float autoplant_spacing_jitter = 0.0f;
    float autoplant_max_distance_variation = 0.0f;
    std::uint32_t flags = 0;

    SceneObjectData();
    ~SceneObjectData();
    void reset();
    bool load(engine::JobState& job, engine::FilePath const& path, bool allow_skinning);
    bool save(engine::JobState& job, engine::FilePath const& path);
    void link_lod_model(SceneObjectLod const* entry, engine::Model* lod_model, engine::Model* base_model, bool, bool apply_fade,
                        float minimum_distance, float maximum_distance);
    void compact();
    void write_base_rotation_and_scale(engine::XMLTagElement* tag) const;
    void write_random_rotation(engine::XMLTagElement* tag) const;
    void write_scale_and_random_scale(engine::XMLTagElement* tag) const;
    void write_behavior_flags(engine::XMLTagElement* tag) const;
    void write_user_colors(engine::XMLTagElement* tag) const;
    SceneObjectUserColor const* user_color(std::int32_t slot) const;
    SceneObjectUserColor* user_color(std::int32_t slot);
    SceneObjectUserColor* add_user_color(std::int32_t slot);
    void assign_user_color(std::int32_t slot, SceneObjectUserColor const& color);
    bool remove_user_color(std::int32_t slot);
    void write_user_textures(engine::XMLTagElement* tag, engine::FilePath const& base_directory, engine::FilePath& relative_path) const;
    void write_lods(engine::XMLTagElement* model, engine::FilePath const& base_directory, engine::FilePath& relative_path) const;
    void write_clips(engine::XMLTagElement* model) const;
    void write_texts(engine::XMLTagElement* tag, engine::FilePath const& base_directory, engine::FilePath& relative_path) const;
    void write_base_transform(engine::XMLTagElement* tag) const;
    engine::Vector3<float> random_scale() const;

private:
    static void add_flag_parameter(engine::XMLTagElement* tag, char const* parameter_name, bool value);
    static void add_value_parameter(engine::XMLTagElement* tag, char const* parameter_name, float value);
    void add_fade_distance_factor(engine::XMLTagElement* tag, float factor) const;
    static float random_noise();
    static void merge_into_base_mesh(engine::StandardMesh* lod, engine::MeshBase* base_mesh, bool apply_fade, float minimum_distance, float maximum_distance);
};

}
