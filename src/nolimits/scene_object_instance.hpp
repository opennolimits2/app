#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/entity.hpp"
#include "engine/entity_message_delegate_interface.hpp"
#include "engine/file_path.hpp"
#include "engine/texture_flag.hpp"
#include "engine/flags.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/light.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/node.hpp"
#include "engine/node_cache.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/rotation_key.hpp"
#include "engine/texture.hpp"
#include "engine/vector.hpp"
#include "nolimits/instance_placement_mode.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/scene_object_instance_bone.hpp"
#include "nolimits/scene_object_instance_effect.hpp"
#include "nolimits/scene_object_instance_element_state.hpp"
#include "nolimits/scene_object_memento.hpp"
#include "nolimits/script_parameter_value.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct GameObject;
struct JobState;
struct Model;
struct MovingObject;
struct TickEntityData;
struct LazyTexture;
struct RefObject;
struct SpinLock;
struct XMLTagElement;

}

namespace engine::nlvm {
struct VMState;
}

namespace nolimits {

enum class SceneObjectInstanceFlag {
    constructed = 1u << 0,
    placed = 1u << 1,
    selected = 1u << 2,
    in_scene = 1u << 3,
    random_animation_start = 1u << 4,
    locked = 1u << 5,
    pending = 1u << 6,
    dims_in_tunnel = 1u << 7,
    uniform_scale = 1u << 8,
    sky_light_dirty = 1u << 9,
    transform_dirty = 1u << 10,
    play_started = 1u << 11,
    scene_entity = 1u << 12,
    hidden = 1u << 13,
    animated = 1u << 14,
    tick_registered = 1u << 15,
    keep_uniform_scale = 1u << 16,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::SceneObjectInstanceFlag> = true;

namespace nolimits {

struct AxisAngle;
struct NLSceneObject;
struct SceneObjectElementTransform;
struct SceneObjectUserColor;
struct ScriptRunner;

struct SceneObjectInstanceLight {
    engine::IntrusivePointer<engine::LightEntity> light;
    engine::IntrusivePointer<engine::NodeRuntimeCacheNode> cache_node;
    std::int32_t node_index = -1;
    engine::Vector3<float> position;
    engine::Vector3<float> direction;
    engine::Vector3<float> up;
    engine::Vector3<float> initial_direction;
    engine::Vector3<float> initial_up;
    engine::Vector3<float> initial_position;
    bool initial_directional = false;
    bool initial_transform_stale = false;
};

struct SceneObjectInstanceUserTextureBinding {
    std::shared_ptr<engine::LazyTexture> texture;
    engine::TextureFlag flags = {};
};

struct SceneObjectInstanceUserTextureSlot {
    engine::FilePath path;
    std::vector<SceneObjectInstanceUserTextureBinding> bindings;
};

using SceneObjectInstanceUserTextureSlots = std::array<SceneObjectInstanceUserTextureSlot, 16>;

struct SceneObjectInstanceEffectEntry {
    std::shared_ptr<SceneObjectInstanceEffect> effect;
};

struct SceneObjectInstanceScripts {
    std::vector<engine::IntrusivePointer<engine::nlvm::VMState>> script_states;
    ScriptParameterMap script_parameters;
    std::vector<SceneObjectInstanceEffectEntry> entries;
    std::vector<engine::IntrusivePointer<engine::RefObject>> objects;

    SceneObjectInstanceScripts() = default;
    SceneObjectInstanceScripts(SceneObjectInstanceScripts const&) = delete;
    SceneObjectInstanceScripts& operator=(SceneObjectInstanceScripts const&) = delete;
    ~SceneObjectInstanceScripts();
};

struct SceneObjectInstance : PickObject, engine::EntityMessageDelegateInterface {
    SceneObjectInstance(engine::JobState* job, std::shared_ptr<NLSceneObject> const* owner);
    ~SceneObjectInstance() override;
    bool on_entity_message(engine::GameObject* sender, void* message) override;
    void const* query_interface(void const* identifier) const override;
    bool handle_message(void* message) override;
    void play_begin() override;
    void tick_in_parallel(engine::TickEntityData const* data) override;
    void play_end() override;
    bool name(std::string* path) override;
    bool pick_available(std::uint64_t index) const override;
    void set_pick_selected(bool selected, std::uint64_t index) override;
    bool pick_selected(std::uint64_t index) const override;
    std::uint64_t pick_count() const override;
    bool pick_locked() const override;
    PickChangeFlags modification_flags() const override;
    engine::IntrusivePointer<engine::RefObject> create_pick_memento(std::uint64_t index, std::uint64_t argument) override;
    bool restore_pick_memento(engine::RefObject* memento) override;
    bool modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) override;
    bool supports_move_type(PickMoveType type, std::uint64_t index) const override;
    engine::Vector3<float> pick_position(std::uint64_t index) const override;
    engine::Matrix4x3rm<double> pick_frame(std::uint64_t index) const override;
    SceneObjectInstance* as_scene_object_instance() override;

    engine::IntrusivePointer<engine::GameObject> game_object;
    std::shared_ptr<NLSceneObject> scene_object;
    std::string given_name;
    engine::Vector3<float> translation;
    engine::Vector3<float> rotation;
    engine::Vector3<float> scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    engine::Matrix4x3rm<float> local_transform = engine::Matrix4x3rm<float>::identity();
    engine::Matrix4x3rm<float> script_transform = engine::Matrix4x3rm<float>::identity();
    engine::Vector3<float> script_translation;
    engine::Vector3<float> script_rotation;
    engine::Vector3<float> script_scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    std::vector<SceneObjectInstanceLight> lights;
    std::vector<SceneObjectInstanceElementState> element_states;
    std::vector<SceneObjectInstanceElementState> bone_states;
    std::unique_ptr<engine::NodeCache> node_cache;
    std::vector<engine::IntrusivePointer<engine::RefObject>> elements;
    std::vector<SceneObjectInstanceBone> bones;
    std::unique_ptr<SceneObjectInstanceUserTextureSlots> user_texture_slots;
    std::unique_ptr<SceneObjectInstanceScripts> scripts;
    double animation_time = 0;
    double minimum_animation_time = 0;
    double maximum_animation_time = 0;
    std::uint32_t render_flags = 0;
    std::uint32_t update_cost = 0;
    std::array<std::uint32_t, 16> user_colors;
    std::array<std::uint8_t, 16> user_colors_enabled = {};
    SceneObjectInstanceFlag flags{};
    InstancePlacementMode placement_mode = InstancePlacementMode::scene_object_default;
    bool transform_changed = false;
    bool script_transform_captured = false;
    bool script_transform_changed = false;
    bool light_changed = false;
    bool hierarchy_changed = false;
    bool light_transforms_pending = false;
    bool element_states_created = false;
    bool scripted = false;
    bool animation_time_changed = false;
    bool update_queued = false;
    bool has_moving_object = false;

    void destroy();
    void release_element_changes();
    bool apply_texture_message(void* message);
    bool answer_user_defined_message(engine::GameObject* sender, void* message);
    void set_locked(bool locked);
    void set_hidden(bool hidden);
    void set_keep_uniform_scale(bool keep_uniform_scale);
    void set_script_translation(engine::Vector3<float> const& value);
    void set_script_scale(engine::Vector3<float> const& value);
    void set_script_rotation(engine::Vector3<float> const& value);
    bool set_scale(engine::Vector3<float> const& value);
    bool set_transform(engine::JobState* job, engine::Vector3<float> const* new_translation, engine::Vector3<float> const* new_scale,
                       engine::Vector3<float> const* new_rotation);
    void update_transform(engine::JobState* job);
    void refresh(bool animated);
    void commit_light_transforms(bool animated, engine::MovingObject* object);
    std::string& set_name(std::string const& value);
    double key_frame_animation_time() const;
    double maximum_key_frame_animation_time() const;
    bool set_rotation(engine::Vector3<float> const& value);
    bool set_translation(engine::Vector3<float> const& value);
    void set_render_flags(std::uint32_t const* value);
    void set_all_lights_enabled(bool value);
    void set_lights_color(float sample_radius, std::uint32_t color);
    std::int32_t element_index(char const* name) const;
    std::int32_t bone_index(std::string const& name) const;
    void set_dims_in_tunnel(bool value);
    void set_placement_mode(InstancePlacementMode value);
    void set_user_color(std::int32_t slot, bool enabled, std::uint32_t color);
    bool user_color_enabled(std::uint32_t slot) const;
    std::uint32_t user_color(std::uint32_t slot) const;
    engine::FilePath const* user_texture_path(std::uint32_t slot) const;
    engine::FilePath* user_texture_path_for_change(std::uint32_t slot);
    void set_user_texture(std::int32_t slot, engine::FilePath const* texture);
    bool is_placed() const;
    void compute_local_transform(bool apply_scene_object_transform, engine::Vector3<float> const* new_translation,
                                 engine::Vector3<float> const* new_rotation, engine::Vector3<float> const* new_scale,
                                 engine::Matrix4x3rm<float>* result, bool* uniform_scale) const;
    void update_light_transforms(engine::Matrix4x3rm<float> const* frame) const;
    void apply_user_colors() const;
    void apply_user_color(engine::GameObject* object, SceneObjectUserColor const& definition, std::uint32_t color) const;
    void set_light_enabled(std::int32_t index, bool directional);
    void set_light_color(std::int32_t index, engine::Vector3<float> const* color, bool linear);
    void add_light_radius(float delta);
    std::int32_t find_light(char const* name) const;
    void light_color(std::int32_t index, engine::Vector3<float>* color, bool linear) const;
    void set_elements_visible(bool visible);
    void set_element_visible(std::int32_t element, bool visible);
    void set_element_video_stream(std::int32_t element, std::uint32_t stream_index, std::uint32_t texture);
    void set_entity_video_stream(std::uint32_t stream_index, std::uint32_t texture);
    void absolute_matrix(engine::Matrix4x4<float>* result) const;
    ScriptParameterValue const* script_parameter_value(std::string const& name) const;
    void selection_bounds(engine::OrientedBoundingBox* result) const;
    engine::Vector3<float> gizmo_origin() const;
    void set_scene_object_element_translation(std::int32_t element, engine::Vector3<float> const& translation);
    void set_scene_object_element_rotation(std::int32_t element, AxisAngle const& rotation);
    void set_scene_object_bone_rotation(std::int32_t bone, AxisAngle const& rotation);
    void set_scene_object_element_scale(std::int32_t element, engine::Vector3<float> const& scale);
    void set_scene_object_elements_visible(bool visible);
    void set_scene_object_key_frame_animation_time(double time);
    void set_scene_object_element_transform(std::int32_t element, SceneObjectElementTransform const& transform);
    void set_scene_object_element_autosprite_rotation_angle(std::int32_t element, float angle);
    void set_scene_object_element_texture_animation_index(std::int32_t element, std::int32_t index);
    void set_scene_object_element_entity_color(std::int32_t element, std::int32_t index, engine::Vector4<float> const& color);
    void scene_object_element_entity_color(std::int32_t element, std::int32_t index, engine::Vector4<float>& color) const;
    void set_scene_object_entity_color(std::int32_t index, engine::Vector4<float> const& color);
    bool scene_object_element_name(std::int32_t element, std::string* name) const;
    bool element_transform(std::int32_t element, SceneObjectElementTransform* transform);
    bool element_absolute_matrix(std::int32_t element, engine::Matrix4x4<float>* matrix);
    bool scene_object_light_enabled(std::int32_t light) const;
    bool scene_object_light_name(std::int32_t light, std::string* name) const;
    float scene_object_light_intensity(std::int32_t light) const;
    void set_scene_object_light_color(std::int32_t light, engine::Vector3<float> const& color, bool linear);
    void set_scene_object_light_enabled(std::int32_t light, bool enabled);
    void set_scene_object_light_position(std::int32_t light, engine::Vector3<float> const& position);
    void set_scene_object_light_spot_direction(std::int32_t light, engine::Vector3<float> const& direction);
    void set_scene_object_light_spot_up_vector(std::int32_t light, engine::Vector3<float> const& up_vector);
    std::int32_t light_for_name(char const* name);
    void remove_from_scene();
    void add_to_scene();
    void finish_script_parameters();
    void set_script_parameters(ScriptParameterMap const* parameters);
    void set_script_parameter(std::string const* name, ScriptParameterValue const* value);
    void bounds(engine::AxisAlignedBoundingBox* bounds) const;
    bool create_scene_object_scripts(engine::JobState* job, ScriptRunner* runner, std::int32_t owner_index);
    void start_scene_object_scripts();
    void stop_scene_object_scripts(engine::JobState* job, ScriptRunner* runner);
    void remove_pending_scene_object_instance();
    void initialize_translation_state(SceneObjectInstanceElementState& state, engine::Node* node);
    void initialize_scale_state(SceneObjectInstanceElementState& state, engine::Node* node);
    void apply_script_rotation(SceneObjectInstanceElementState& state, engine::Node* node, AxisAngle const& rotation);
    engine::Node* mesh_node_at(std::size_t index);
    SceneObjectInstanceElementState& element_state_at(std::size_t index);
    engine::Model const* active_model() const;
    void set_light_vector(std::int32_t light, engine::Vector3<float> SceneObjectInstanceLight::*field, engine::Vector3<float> const& value);
    SceneObjectInstanceScripts& ensure_instance_scripts();
    void apply_element_state(SceneObjectInstanceElementState& state, engine::MovingObject* object) const;
    engine::Model* instance_model() const;
    SceneObjectInstanceUserTextureSlots* acquire_user_texture_slots();
    void write_script_parameters(engine::XMLTagElement* instance_tag, engine::FilePath const& directory);
    void write_user_textures(engine::XMLTagElement* instance_tag, engine::FilePath const& directory);
    void write_instance(engine::XMLTagElement* scenery, std::string const& object_identifier, engine::FilePath const& directory);

private:
    static float snapped_scale(float value);
};

void compose_instance_frame(engine::Vector3<float> const* rotation, engine::Vector3<float> const* translation, engine::Vector3<float> const* scale,
                            engine::Matrix4x3rm<float>* frame);

void apply_user_color_parameter(engine::GameObject* object, std::uint32_t slot, engine::Vector4<float> const* value);

void merge_game_object_bounds(engine::OrientedBoundingBox* bounds, engine::GameObject* object);
void merge_game_object_axis_aligned_bounds(engine::AxisAlignedBoundingBox* bounds, engine::GameObject* object);

void queue_scene_object_instance_update(SceneObjectInstance* instance);
void update_pending_scene_object_instances(bool hierarchy_in_workers, bool use_all_threads);
std::vector<SceneObjectInstance*>& pending_scene_object_instances();
engine::SpinLock& pending_scene_object_instances_lock();

float random_scale_factor(float noise, float spread);

inline std::string const& instance_name(SceneObjectInstance const* instance) {
    return instance->given_name;
}
}
