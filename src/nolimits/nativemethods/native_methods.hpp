#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/mutex.hpp"
#include "engine/nlvm/vm_native_full_run_method.hpp"
#include "engine/nlvm/vm_native_stack_run_method.hpp"
#include "engine/nlvm/matrix4x4f_fields.hpp"
#include "engine/nlvm/vector3f_fields.hpp"
#include "engine/nlvm/vector4f_fields.hpp"
#include "engine/quaternion.hpp"
#include "engine/ref_object.hpp"
#include "engine/spin_lock.hpp"
#include "engine/vector.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "nolimits/scene_object_instance_control.hpp"
#include "nolimits/section_node_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct ExternalRideCamera;
}

namespace nolimits {

engine::SpinLock& weather_spin_lock();
engine::SpinLock& day_sim_spin_lock();
std::uint32_t const& static_sound_native_type();
std::uint32_t const& streamed_sound_native_type();
std::uint32_t const& streamed_video_native_type();
std::uint32_t const& script_track_triggers_native_type();
inline std::array<std::int32_t, 256> telemetry_custom_bool_values{};
inline std::array<float, 256> telemetry_custom_float_values{};
engine::Mutex& simulation_mutex();
void const* coaster_interface();
engine::nlvm::ClassName& editor_class_name();
engine::nlvm::ClassName& park_class_name();
engine::nlvm::ClassName& simulator_class_name();
engine::nlvm::ClassName& static_sound_class_name();
engine::nlvm::ClassName& streamed_sound_class_name();
engine::nlvm::ClassName& streamed_video_class_name();
inline std::uint32_t plugin_vm_state_key = 0;

struct PlayViews;

engine::IntrusivePointer<engine::RefObject> entity_for_id(std::uint32_t entity);

engine::RefObject* resolve_native_object(engine::nlvm::VMState* state, std::uint32_t entity, void const* interface);

struct NLCoaster;

NLCoaster* coaster_for_entity(engine::nlvm::VMState* state, std::uint32_t entity);

struct BlockSystem;
struct SceneObjectInstance;

void const* scene_object_interface();
void const* track_trigger_interface();
SceneObjectInstance* scene_object_instance_for_entity(engine::nlvm::VMState* state, std::int32_t entity);

struct SimulationLock {
    engine::Mutex& mutex;

    SimulationLock();
    ~SimulationLock();
    SimulationLock(SimulationLock const&) = delete;
    SimulationLock& operator=(SimulationLock const&) = delete;
};

}

namespace nolimits::nativemethods::com::nolimitscoaster {

using engine::nlvm::RuntimeMethod;
using engine::nlvm::VMState;

struct Coaster : engine::nlvm::NativeMethodObject {
    Coaster();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField entity;
    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;
    engine::nlvm::NativeField track_pos_coaster;
    engine::nlvm::NativeField track_pos_track_index;
    engine::nlvm::NativeField track_pos_position;
};

struct Block : engine::nlvm::NativeMethodObject {
    Block();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField coaster;
    engine::nlvm::NativeField section;
};

struct SceneObject : engine::nlvm::NativeMethodObject {
    SceneObject();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField entity;
    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;
    engine::nlvm::native::nlvm_::math3d::Vector4fFields vector4f_fields;
    engine::nlvm::native::nlvm_::math3d::Matrix4x4fFields matrix_fields;
};

struct SceneObjectElement : engine::nlvm::NativeMethodObject {
    SceneObjectElement();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField entity;
    engine::nlvm::NativeField element;
    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;
    engine::nlvm::native::nlvm_::math3d::Vector4fFields vector4f_fields;
    engine::nlvm::native::nlvm_::math3d::Matrix4x4fFields matrix_fields;
};

struct SceneObjectLight : engine::nlvm::NativeMethodObject {
    SceneObjectLight();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField entity;
    engine::nlvm::NativeField light;
    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;
};

struct SpecialTrack : engine::nlvm::NativeMethodObject {
    SpecialTrack();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField special_track_index;
    engine::nlvm::NativeField coaster;
    engine::nlvm::NativeField coaster_object;
    engine::nlvm::native::nlvm_::math3d::Matrix4x4fFields matrix_fields;
};

struct Simulator : engine::nlvm::NativeMethodObject {
    Simulator();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;
    engine::nlvm::native::nlvm_::math3d::Matrix4x4fFields matrix_fields;
    engine::nlvm::NativeField track_pos_coaster;
    engine::nlvm::NativeField track_pos_track_index;
    engine::nlvm::NativeField track_pos_position;

    static std::string game_state_identifier(engine::nlvm::NativeContext const& context, std::uint32_t handle);
};

struct TrackTrigger : engine::nlvm::NativeMethodObject {
    TrackTrigger();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField entity;
    engine::nlvm::NativeField message_type;
    engine::nlvm::NativeField message_source;
    engine::nlvm::NativeField message_train;
};

struct Train : engine::nlvm::NativeMethodObject {
    Train();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField coaster;
    engine::nlvm::NativeField train_index;
    engine::nlvm::NativeField onboard_sound;
    engine::nlvm::native::nlvm_::math3d::Matrix4x4fFields matrix_fields;
    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;

    void store_orientation_and_position(engine::nlvm::VMState* state, std::array<std::uint32_t, 4> const& handles, engine::Matrix4x3rm<double> const& frame) const;

private:
    void store_vector(engine::nlvm::VMState* state, std::uint32_t handle, float x, float y, float z) const;
};

struct Experimental : engine::nlvm::NativeMethodObject {
    Experimental();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::native::nlvm_::math3d::Matrix4x4fFields matrix_fields;
    engine::nlvm::native::nlvm_::math3d::Vector4fFields vector4f_fields;
    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;
    engine::nlvm::NativeField entity;

    std::uint32_t elements_array(engine::nlvm::VMState* state, std::uint32_t handle) const;
    engine::Matrix4x4<float> read_matrix(engine::nlvm::VMState* state, std::uint32_t handle) const;
    engine::Quaternion<float> read_quaternion(engine::nlvm::VMState* state, std::uint32_t handle) const;
};

struct ExternalRideView : engine::nlvm::NativeMethodObject {
    ExternalRideView();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField entity;
    engine::nlvm::native::nlvm_::math3d::Matrix4x4fFields matrix_fields;
    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;

    ExternalRideCamera* resolve_camera(engine::nlvm::VMState* state, std::uint32_t handle) const;
};

struct InteractionObject : engine::nlvm::NativeMethodObject {
    InteractionObject();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField entity;
    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;
    engine::nlvm::NativeField active;
    engine::nlvm::NativeField enabled;
};

struct NoLimits : engine::nlvm::NativeMethodObject {
    NoLimits();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField editor;
    engine::nlvm::NativeField simulator;
};

struct StaticSound : engine::nlvm::NativeMethodObject {
    StaticSound();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;
};

struct TrackPos : engine::nlvm::NativeMethodObject {
    TrackPos();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;

    engine::nlvm::NativeField coaster;
    engine::nlvm::NativeField track_index;
    engine::nlvm::NativeField position;
    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;
    engine::nlvm::native::nlvm_::math3d::Matrix4x4fFields matrix_fields;
};

namespace Editor_ {

struct GetPark : engine::nlvm::VMNativeFullRunMethod {
    GetPark();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;
    void run(VMState* state) override;

    engine::nlvm::NativeField park;
};

}

namespace Tools_ {

struct MatrixToPitchHeadBankPosScale : engine::nlvm::VMNativeStackRunMethod {
    MatrixToPitchHeadBankPosScale();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;
    void run(VMState* state) override;

    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;
    engine::nlvm::native::nlvm_::math3d::Matrix4x4fFields matrix_fields;

private:
    void set_vector3(VMState* state, std::uint32_t handle, engine::Vector3<float> const& value) const;
};

template <bool with_alpha>
struct ConvertToLinearFromSrgb : engine::nlvm::VMNativeStackRunMethod {
    ConvertToLinearFromSrgb();
    void resolve_fields(engine::nlvm::VirtualMachine* machine) override;
    void run(VMState* state) override;

    engine::nlvm::native::nlvm_::math3d::Vector3fFields vector3f_fields;
    engine::nlvm::native::nlvm_::math3d::Vector4fFields vector4f_fields;
};

template <>
void ConvertToLinearFromSrgb<false>::resolve_fields(engine::nlvm::VirtualMachine* machine);
template <>
void ConvertToLinearFromSrgb<true>::resolve_fields(engine::nlvm::VirtualMachine* machine);
template <>
void ConvertToLinearFromSrgb<false>::run(VMState* state);
template <>
void ConvertToLinearFromSrgb<true>::run(VMState* state);

}

NLCoaster* coaster_of_this(VMState* state, RuntimeMethod const* method);

void coaster_intern_native_get_coaster_style_id(VMState* state);
void coaster_intern_get_train_count(VMState* state);
void coaster_is_emergency_stop(VMState* state, RuntimeMethod const* method);
void coaster_get_block_system_mode(VMState* state, RuntimeMethod const* method);
void coaster_is_scripted_operation_mode(VMState* state, RuntimeMethod const* method);
void coaster_can_change_emergency_stop(VMState* state, RuntimeMethod const* method);

void simulator_get_cur_abs_simulation_time_sec(VMState* state);
void simulator_get_cur_simulation_tick_sec(VMState* state);
void simulator_get_cur_simulation_speed(VMState* state);
void simulator_get_cur_unscaled_tick_sec(VMState* state);
void simulator_get_cur_wind_speed(VMState* state);
void simulator_get_cur_wind_azimuth(VMState* state);
void simulator_get_cur_sun_azimuth(VMState* state);
void simulator_get_cur_sun_elevation(VMState* state);
void simulator_get_cur_time_of_day(VMState* state);
void simulator_set_cur_time_of_day(VMState* state);
void simulator_is_paused(VMState* state);
void simulator_set_rain_intensity(VMState* state);
void simulator_get_rain_intensity(VMState* state);
void simulator_set_snow_intensity(VMState* state);
void simulator_get_snow_intensity(VMState* state);
void simulator_set_fog_intensity(VMState* state);
void simulator_get_fog_intensity(VMState* state);
void simulator_set_wind_intensity(VMState* state);
void simulator_get_wind_intensity(VMState* state);
void simulator_set_overcast_intensity(VMState* state);
void simulator_get_overcast_intensity(VMState* state);
void simulator_set_cloud_intensity(VMState* state);
void simulator_get_cloud_intensity(VMState* state);
void simulator_set_thunder_intensity(VMState* state);
void simulator_get_thunder_intensity(VMState* state);
void simulator_get_coaster_count(VMState* state);
void simulator_intern_get_coaster_at(VMState* state);
void simulator_get_terrain_height(VMState* state);

void static_sound_get_length(VMState* state);
void static_sound_play(VMState* state);
void static_sound_play_loop(VMState* state);
void static_sound_stop(VMState* state);
void static_sound_stop_faded(VMState* state);
void static_sound_set_ambient_mode(VMState* state);
void static_sound_set_gain(VMState* state);
void static_sound_set_gain_faded(VMState* state);
void static_sound_set_pitch(VMState* state);
void static_sound_set_doppler_mode(VMState* state);
void static_sound_set_distance_parameters(VMState* state);
void static_sound_set_environment_mode(VMState* state);

void streamed_sound_play(VMState* state);
void streamed_sound_play_loop(VMState* state);
void streamed_sound_stop(VMState* state);
void streamed_sound_stop_faded(VMState* state);
void streamed_sound_set_gain(VMState* state);
void streamed_sound_set_gain_faded(VMState* state);

void tools_cubic_ramp(VMState* state);
void tools_quintic_ramp(VMState* state);
void tools_lerp_float(VMState* state);
void tools_lerp_double(VMState* state);
void tools_perlin_noise(VMState* state);
void tools_switch_ramp_c1(VMState* state);
void tools_switch_ramp_c2(VMState* state);

void coaster_intern_native_block_or_section_node_is_section_with_section_id(VMState* state);
void coaster_intern_native_block_or_section_node_is_block_with_section_id(VMState* state);

void block_get_number_of_trains_on_block(VMState* state, RuntimeMethod const* method);
void block_set_state(VMState* state, RuntimeMethod const* method);
void block_get_state(VMState* state, RuntimeMethod const* method);
void block_get_normal_mode_state(VMState* state, RuntimeMethod const* method);

void simulator_intern_is_coaster(VMState* state);
void simulator_intern_is_sco(VMState* state);
void simulator_intern_is_track_trigger(VMState* state);
void track_trigger_intern_get_coaster_event_count(VMState* state);
void track_trigger_intern_get_coaster_event(VMState* state, RuntimeMethod const* method);

void section_intern_set_section_node_state(VMState* state);
void section_intern_get_section_node_state(VMState* state);
void section_intern_get_section_node_state_double(VMState* state);

void scene_object_get_element_count(VMState* state, RuntimeMethod const* method);
void scene_object_get_light_count(VMState* state, RuntimeMethod const* method);
void scene_object_get_key_frame_animation_time(VMState* state, RuntimeMethod const* method);
void scene_object_get_max_key_frame_animation_time(VMState* state, RuntimeMethod const* method);
void scene_object_get_matrix_into(VMState* state, RuntimeMethod const* method);
void scene_object_get_rotation_into(VMState* state, RuntimeMethod const* method);
void scene_object_get_scale_into(VMState* state, RuntimeMethod const* method);
void scene_object_get_translation_into(VMState* state, RuntimeMethod const* method);
void scene_object_set_elements_visible(VMState* state, RuntimeMethod const* method);
void scene_object_set_entity_color(VMState* state, RuntimeMethod const* method);
void scene_object_set_entity_color_at(VMState* state, RuntimeMethod const* method);
void scene_object_set_key_frame_animation_time(VMState* state, RuntimeMethod const* method);
void scene_object_set_rotation_components(VMState* state, RuntimeMethod const* method);
void scene_object_set_rotation(VMState* state, RuntimeMethod const* method);
void scene_object_set_scale_components(VMState* state, RuntimeMethod const* method);
void scene_object_set_scale(VMState* state, RuntimeMethod const* method);
void scene_object_set_translation_components(VMState* state, RuntimeMethod const* method);
void scene_object_set_translation(VMState* state, RuntimeMethod const* method);

void scene_object_element_get_entity_color(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_autosprite_rotation_angle(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_entity_color(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_entity_color_at(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_matrix(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_rotation_euler(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_rotation_axis_angle(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_scale(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_scale_components(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_translation(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_translation_components(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_texture_animation_index(VMState* state, RuntimeMethod const* method);
void scene_object_element_set_visible(VMState* state, RuntimeMethod const* method);

void scene_object_light_get_color(VMState* state, RuntimeMethod const* method);
void scene_object_light_get_color_linear(VMState* state, RuntimeMethod const* method);
void scene_object_light_is_enabled(VMState* state, RuntimeMethod const* method);
void scene_object_light_get_intensity(VMState* state, RuntimeMethod const* method);
void scene_object_light_set_color(VMState* state, RuntimeMethod const* method);
void scene_object_light_set_color_linear(VMState* state, RuntimeMethod const* method);
void scene_object_light_set_color_components(VMState* state, RuntimeMethod const* method);
void scene_object_light_set_color_linear_components(VMState* state, RuntimeMethod const* method);
void scene_object_light_set_enabled(VMState* state, RuntimeMethod const* method);
void scene_object_light_set_position(VMState* state, RuntimeMethod const* method);
void scene_object_light_set_spot_direction(VMState* state, RuntimeMethod const* method);
void scene_object_light_set_spot_up_vector(VMState* state, RuntimeMethod const* method);

void scene_object_get_name(VMState* state, RuntimeMethod const* method);
void track_trigger_get_name(VMState* state, RuntimeMethod const* method);

void special_track_can_change_switch_direction(VMState* state, RuntimeMethod const* method);
void special_track_can_change_manual_switch_direction(VMState* state, RuntimeMethod const* method);
void special_track_get_number_of_switch_directions(VMState* state, RuntimeMethod const* method);
void special_track_get_moveable_branch_count(VMState* state, RuntimeMethod const* method);
void special_track_get_set_switch_direction(VMState* state, RuntimeMethod const* method);
void special_track_get_switch_direction(VMState* state, RuntimeMethod const* method);
void special_track_get_switch_time(VMState* state, RuntimeMethod const* method);
void special_track_get_visible_switch_state(VMState* state, RuntimeMethod const* method);
void special_track_set_can_manual_switch_direction(VMState* state, RuntimeMethod const* method);
void special_track_set_manual_switch_direction(VMState* state, RuntimeMethod const* method);
void special_track_set_switch_direction(VMState* state, RuntimeMethod const* method);

void simulator_get_field_of_view_x_angle(VMState* state, RuntimeMethod const* method);
void simulator_get_field_of_view_y_angle(VMState* state, RuntimeMethod const* method);
void simulator_get_view_position(VMState* state, RuntimeMethod const* method);
void simulator_get_view_matrix(VMState* state, RuntimeMethod const* method);

void train_get_bogie_count(VMState* state, RuntimeMethod const* method);
void train_get_bogie_matrix(VMState* state, RuntimeMethod const* method);
void train_get_bogie_orientation_and_position(VMState* state, RuntimeMethod const* method);
void train_get_car_count(VMState* state, RuntimeMethod const* method);
void train_get_car_matrix(VMState* state, RuntimeMethod const* method);
void train_get_car_orientation_and_position(VMState* state, RuntimeMethod const* method);
void train_get_speed(VMState* state, RuntimeMethod const* method);
void train_get_harness_state(VMState* state, RuntimeMethod const* method);
void train_is_lashed_to_track(VMState* state, RuntimeMethod const* method);
void train_set_lashed_to_track(VMState* state, RuntimeMethod const* method);

void block_intern_set_block_node_state(VMState* state);
void block_intern_get_block_node_state(VMState* state);
void button_get_assigned_key_string(VMState* state);
void coaster_intern_get_name(VMState* state);
void coaster_intern_native_get_section_id_with_block_or_section_name(VMState* state);
void coaster_intern_native_get_special_track_index_with_name(VMState* state);
void coaster_intern_native_get_scripted_block_system_events(VMState* state);
void coaster_intern_native_get_block_or_section_node_name_with_section_id(VMState* state);
void entity_get_entity_id_for_name(VMState* state);
void entity_get_entity_ids_for_name(VMState* state);
void entity_get_entity_name_for_id(VMState* state);
void experimental_get_bone_index(VMState* state);
void experimental_get_seat_count(VMState* state);
void experimental_get_telemetry_custom_bool(VMState* state);
void experimental_get_telemetry_custom_float(VMState* state);
void experimental_update_vcs_tex(VMState* state);
void experimental_update_vcs_audio(VMState* state);
void interaction_object_intern_create_interaction_object(VMState* state);
void interaction_object_intern_may_have_action_events(VMState* state);
void no_limits_get_version(VMState* state);
void no_limits_get_vr_connection_state(VMState* state);
void park_get_terrain_vertex_dim_x(VMState* state);
void park_get_terrain_vertex_dim_y(VMState* state);
void park_get_terrain_height_at_vertex(VMState* state);
void park_set_terrain_height_at_vertex(VMState* state);
void park_get_terrain_heights_at_vertices(VMState* state);
void park_set_terrain_heights_at_vertices(VMState* state);
void script_intern_detect_if_on_late_update_is_implemented(VMState* state);
void script_intern_get_resource_path_for_id(VMState* state);
void script_intern_get_resources_from_state(VMState* state);
void script_resolve_parent_entity_id(VMState* state);
void script_resolve_my_entity_id(VMState* state);
void script_wait_milliseconds(VMState* state);
void script_wait_seconds(VMState* state);
void script_yield(VMState* state);
void simulator_register_as_frame_listener(VMState* state);
void simulator_unregister_as_frame_listener(VMState* state);
void simulator_intern_create_external_ride_view(VMState* state);
void simulator_intern_get_scene_object_entity_ids_for_unique_identifier(VMState* state);
void simulator_delete_game_state(VMState* state);
void simulator_save_game_state(VMState* state);
void simulator_load_game_state(VMState* state);
void static_sound_load_from_resource_id(VMState* state);
void static_sound_intern_load_from_file(VMState* state);
void streamed_sound_load_from_resource_id(VMState* state);
void streamed_sound_intern_load_from_file(VMState* state);
void streamed_sound_get_streaming_position(VMState* state);
void streamed_video_intern_load_from_file(VMState* state);
void streamed_video_play(VMState* state);
void streamed_video_play_loop(VMState* state);
void streamed_video_stop(VMState* state);
void streamed_video_set_audio_gain(VMState* state);
void streamed_video_get_streaming_position(VMState* state);
void tools_intern_load_text_file(VMState* state);
void tools_load_text_file_from_resource_id(VMState* state);
void tools_intern_load_binary_file(VMState* state);
void tools_load_binary_file_from_resource_id(VMState* state);
void track_trigger_native_find_coaster_parent_id(VMState* state);
void track_trigger_native_add_track_trigger_at_position_with_offset(VMState* state);
void block_register_state(VMState* state, RuntimeMethod const* method);
void button_is_pressed(VMState* state, RuntimeMethod const* method);
void coaster_intern_native_get_special_track_name_for_index(VMState* state, RuntimeMethod const* method);
void coaster_register_as_block_system_controller_listener(VMState* state, RuntimeMethod const* method);
void coaster_unregister_as_block_system_controller_listener(VMState* state, RuntimeMethod const* method);
void coaster_intern_find_nearest_track(VMState* state, RuntimeMethod const* method);
void coaster_intern_find_nearest_train(VMState* state, RuntimeMethod const* method);
void coaster_can_set_block_system_mode(VMState* state, RuntimeMethod const* method);
void coaster_request_reset(VMState* state, RuntimeMethod const* method);
void coaster_set_block_system_mode(VMState* state, RuntimeMethod const* method);
void coaster_set_emergency_stop(VMState* state, RuntimeMethod const* method);
void experimental_get_motion_simulator_pitch_roll(VMState* state, RuntimeMethod const* method);
void experimental_get_vr_hand_controllers(VMState* state, RuntimeMethod const* method);
void experimental_set_bone_rotation(VMState* state, RuntimeMethod const* method);
void experimental_init_vcs(VMState* state, RuntimeMethod const* method);
void experimental_matrix_to_quaternion(VMState* state, RuntimeMethod const* method);
void experimental_quaternion_to_matrix(VMState* state, RuntimeMethod const* method);
void experimental_slerp_shortest_arc(VMState* state, RuntimeMethod const* method);
void external_ride_view_deactivate(VMState* state, RuntimeMethod const* method);
void external_ride_view_is_active(VMState* state, RuntimeMethod const* method);
void external_ride_view_is_in_walk_mode(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_button_help_description(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_camera_matrix(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_enter_warp_point(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_enter_warp_point_auto_activate(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_enter_warp_point_enabled(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_label(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_clamp_angles_enabled(VMState* state, RuntimeMethod const* method);
void interaction_object_is_cursor_hovering(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_morphing_enabled(VMState* state, RuntimeMethod const* method);
void external_ride_view_get_current_car_index(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_current_car_index(VMState* state, RuntimeMethod const* method);
void external_ride_view_get_current_seat_index(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_current_seat_index(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_exit_view_absolute(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_exit_view_enabled(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_exit_view_position(VMState* state, RuntimeMethod const* method);
void external_ride_view_set_exit_view_look_direction(VMState* state, RuntimeMethod const* method);
void interaction_object_intern_consume_action_event(VMState* state, RuntimeMethod const* method);
void interaction_object_set_enabled(VMState* state, RuntimeMethod const* method);
void interaction_object_set_position(VMState* state, RuntimeMethod const* method);
void interaction_object_set_process_action_events_when_disabled(VMState* state, RuntimeMethod const* method);
void interaction_object_set_radius(VMState* state, RuntimeMethod const* method);
void interaction_object_set_active(VMState* state, RuntimeMethod const* method);
void no_limits_get_editor(VMState* state, RuntimeMethod const* method);
void no_limits_get_simulator(VMState* state, RuntimeMethod const* method);
void scene_object_find_element_for_name(VMState* state, RuntimeMethod const* method);
void scene_object_find_light_for_name(VMState* state, RuntimeMethod const* method);
void scene_object_intern_get_boolean_parameter(VMState* state, RuntimeMethod const* method);
void scene_object_intern_get_coaster_parameter(VMState* state, RuntimeMethod const* method);
void scene_object_intern_get_double_parameter(VMState* state, RuntimeMethod const* method);
void scene_object_intern_get_integer_parameter(VMState* state, RuntimeMethod const* method);
void scene_object_intern_get_track_trigger_parameter(VMState* state, RuntimeMethod const* method);
void scene_object_intern_set_entity_video_stream(VMState* state, RuntimeMethod const* method);
void scene_object_intern_get_resource_path_for_parameter_id(VMState* state, RuntimeMethod const* method);
void scene_object_intern_get_special_track_parameter_coaster(VMState* state, RuntimeMethod const* method);
void scene_object_intern_get_special_track_parameter_special_track_index(VMState* state, RuntimeMethod const* method);
void scene_object_intern_get_block_parameter_coaster_and_section_id(VMState* state, RuntimeMethod const* method);
void scene_object_intern_get_block_parameter_block_name(VMState* state, RuntimeMethod const* method);
void scene_object_get_absolute_matrix(VMState* state, RuntimeMethod const* method);
void scene_object_get_matrix(VMState* state, RuntimeMethod const* method);
void scene_object_get_rotation(VMState* state, RuntimeMethod const* method);
void scene_object_get_scale(VMState* state, RuntimeMethod const* method);
void scene_object_get_string_parameter(VMState* state, RuntimeMethod const* method);
void scene_object_get_translation(VMState* state, RuntimeMethod const* method);
void scene_object_set_matrix(VMState* state, RuntimeMethod const* method);
void scene_object_element_get_absolute_matrix(VMState* state, RuntimeMethod const* method);
void scene_object_element_get_absolute_translation(VMState* state, RuntimeMethod const* method);
void scene_object_element_get_matrix(VMState* state, RuntimeMethod const* method);
void scene_object_element_get_name(VMState* state, RuntimeMethod const* method);
void scene_object_light_get_name(VMState* state, RuntimeMethod const* method);
void script_intern_get_cur_simulation_tick_sec(VMState* state, RuntimeMethod const* method);
void script_wait_until_next_frame(VMState* state, RuntimeMethod const* method);
void simulator_get_terrain_height_and_normal_approx(VMState* state, RuntimeMethod const* method);
void simulator_get_terrain_height_and_normal(VMState* state, RuntimeMethod const* method);
void simulator_intern_find_nearest_coaster_track(VMState* state, RuntimeMethod const* method);
void simulator_is_viewer_inside_sphere(VMState* state, RuntimeMethod const* method);
void special_track_get_moveable_branch_matrix(VMState* state, RuntimeMethod const* method);
void static_sound_set_position(VMState* state, RuntimeMethod const* method);
void static_sound_set_position_components(VMState* state, RuntimeMethod const* method);
void track_pos_intern_get_center_rails_pos(VMState* state, RuntimeMethod const* method);
void track_pos_intern_get_center_rails_matrix(VMState* state, RuntimeMethod const* method);
void track_pos_intern_move_on_center_rails(VMState* state, RuntimeMethod const* method);
void train_get_onboard_streamed_sound(VMState* state, RuntimeMethod const* method);
void train_set_onboard_streamed_sound(VMState* state, RuntimeMethod const* method);

}
