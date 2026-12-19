#include "engine/nlvm/native_object_initialization.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/virtual_machine_environment.hpp"
#include "engine/nlvm/vm_native_method.hpp"
#include "engine/nlvm/vm_native_method_run_function.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/virtual_machine_environment.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
engine::SpinLock& plugin_native_types_lock() {
    static engine::SpinLock lock;
    return lock;
}

std::array<std::uint32_t, 7>& plugin_native_types() {
    static std::array<std::uint32_t, 7> types{};
    return types;
}

std::uint32_t const& static_sound_native_type() {
    return plugin_native_types()[1];
}

std::uint32_t const& streamed_sound_native_type() {
    return plugin_native_types()[2];
}

std::uint32_t const& streamed_video_native_type() {
    return plugin_native_types()[3];
}

std::uint32_t const& script_track_triggers_native_type() {
    return plugin_native_types()[4];
}

std::uint32_t const& script_generic_owner_container_native_type() {
    return plugin_native_types()[5];
}
}

namespace nolimits::nativemethods::com::nolimitscoaster {
std::uint32_t const& script_resource_map_native_type() {
    return plugin_native_types()[0];
}
}

namespace nolimits {
namespace {
using namespace engine::nlvm;
using namespace nolimits::nativemethods::com::nolimitscoaster;

void initialize_native_type_ids() {
    plugin_native_types_lock().lock();
    auto& types = plugin_native_types();
    if (plugin_vm_state_key == 0) {
        plugin_vm_state_key = next_native_type_id();
    }
    for (auto index = std::size_t{0}; index != types.size(); ++index) {
        if (types[index] == 0) {
            types[index] = next_native_type_id();
        }
    }
    plugin_native_types_lock().unlock();
}

}

void NLVirtualMachineEnvironment::register_nolimits_natives() {
    auto const block_class = intern_string("com/nolimitscoaster/Block");
    auto const button_class = intern_string("com/nolimitscoaster/Button");
    auto const coaster_class = intern_string("com/nolimitscoaster/Coaster");
    auto const editor_class = intern_string("com/nolimitscoaster/Editor");
    auto const entity_class = intern_string("com/nolimitscoaster/Entity");
    auto const experimental_class = intern_string("com/nolimitscoaster/Experimental");
    auto const external_ride_view_class = intern_string("com/nolimitscoaster/ExternalRideView");
    auto const interaction_object_class = intern_string("com/nolimitscoaster/InteractionObject");
    auto const no_limits_class = intern_string("com/nolimitscoaster/NoLimits");
    auto const park_class = intern_string("com/nolimitscoaster/Park");
    auto const scene_object_class = intern_string("com/nolimitscoaster/SceneObject");
    auto const scene_object_element_class = intern_string("com/nolimitscoaster/SceneObjectElement");
    auto const scene_object_light_class = intern_string("com/nolimitscoaster/SceneObjectLight");
    auto const script_class = intern_string("com/nolimitscoaster/Script");
    auto const section_class = intern_string("com/nolimitscoaster/Section");
    auto const simulator_class = intern_string("com/nolimitscoaster/Simulator");
    auto const special_track_class = intern_string("com/nolimitscoaster/SpecialTrack");
    auto const static_sound_class = intern_string("com/nolimitscoaster/StaticSound");
    auto const streamed_sound_class = intern_string("com/nolimitscoaster/StreamedSound");
    auto const streamed_video_class = intern_string("com/nolimitscoaster/StreamedVideo");
    auto const tools_class = intern_string("com/nolimitscoaster/Tools");
    auto const track_pos_class = intern_string("com/nolimitscoaster/TrackPos");
    auto const track_trigger_class = intern_string("com/nolimitscoaster/TrackTrigger");
    auto const train_class = intern_string("com/nolimitscoaster/Train");
    auto const particle_system_class = intern_string("nlvm/particle/ParticleSystem");
    engine::IntrusivePointer block_natives(new Block());
    register_native(block_class, "getNumberOfTrainsOnBlock", "()I", false, false, 0, block_natives.get(), block_natives.get(), &block_get_number_of_trains_on_block);
    register_native(block_class, "registerState", "(ILnlvm/lang/String;I)V", false, false, 0, block_natives.get(), block_natives.get(), &block_register_state);
    register_native(block_class, "setState", "(I)V", false, false, 0, block_natives.get(), block_natives.get(), &block_set_state);
    register_native(block_class, "getState", "()I", false, false, 0, block_natives.get(), block_natives.get(), &block_get_state);
    register_native(block_class, "getNormalModeState", "(I)I", false, false, 0, block_natives.get(), block_natives.get(), &block_get_normal_mode_state);
    register_native_function(block_class, "internSetBlockNodeState", "(IIII)I", true, &block_intern_set_block_node_state);
    register_native_function(block_class, "internGetBlockNodeState", "(III)I", true, &block_intern_get_block_node_state);
    register_native(button_class, "isPressed", "(I)Z", true, false, 0, nullptr, nullptr, &button_is_pressed);
    register_native_function_in_frame(button_class, "getAssignedKeyString", "(I)Lnlvm/lang/String;", true, &button_get_assigned_key_string, 16);
    engine::IntrusivePointer coaster_natives(new Coaster());
    register_native_function(coaster_class, "internNativeGetCoasterStyleId", "(I)I", true, &coaster_intern_native_get_coaster_style_id);
    register_native_function_in_frame(coaster_class, "internGetName", "(I)Lnlvm/lang/String;", true, &coaster_intern_get_name, 16);
    register_native_function(coaster_class, "internGetTrainCount", "(I)I", true, &coaster_intern_get_train_count);
    register_native_function(coaster_class, "internNativeGetSectionIdWithBlockOrSectionName", "(ILnlvm/lang/String;)I", true, &coaster_intern_native_get_section_id_with_block_or_section_name);
    register_native_function(coaster_class, "internNativeBlockOrSectionNodeIsSectionWithSectionId", "(II)Z", true, &coaster_intern_native_block_or_section_node_is_section_with_section_id);
    register_native_function(coaster_class, "internNativeBlockOrSectionNodeIsBlockWithSectionId", "(II)Z", true, &coaster_intern_native_block_or_section_node_is_block_with_section_id);
    register_native_function(coaster_class, "internNativeGetSpecialTrackIndexWithName", "(ILnlvm/lang/String;)I", true, &coaster_intern_native_get_special_track_index_with_name);
    register_native(coaster_class, "internNativeGetSpecialTrackNameForIndex", "(II)Lnlvm/lang/String;", true, true, 16, coaster_natives.get(), coaster_natives.get(), &coaster_intern_native_get_special_track_name_for_index);
    register_native(coaster_class, "registerAsBlockSystemControllerListener", "()V", false, true, 16, coaster_natives.get(), coaster_natives.get(), &coaster_register_as_block_system_controller_listener);
    register_native(coaster_class, "unregisterAsBlockSystemControllerListener", "()V", false, true, 16, coaster_natives.get(), coaster_natives.get(), &coaster_unregister_as_block_system_controller_listener);
    register_native_function_in_frame(coaster_class, "internNativeGetScriptedBlockSystemEvents", "(I)[I", true, &coaster_intern_native_get_scripted_block_system_events, 16);
    register_native_function_in_frame(coaster_class, "internNativeGetBlockOrSectionNodeNameWithSectionId", "(II)Lnlvm/lang/String;", true, &coaster_intern_native_get_block_or_section_node_name_with_section_id, 16);
    register_native(coaster_class, "internFindNearestTrack", "(ILnlvm/math3d/Vector3f;FLcom/nolimitscoaster/TrackPos;)Z", true, false, 0, coaster_natives.get(), coaster_natives.get(), &coaster_intern_find_nearest_track);
    register_native(coaster_class, "internFindNearestTrain", "(ILnlvm/math3d/Vector3f;F)I", true, false, 0, coaster_natives.get(), coaster_natives.get(), &coaster_intern_find_nearest_train);
    register_native(coaster_class, "canSetBlockSystemMode", "(I)Z", false, false, 0, coaster_natives.get(), coaster_natives.get(), &coaster_can_set_block_system_mode);
    register_native(coaster_class, "canChangeEmergencyStop", "()Z", false, false, 0, coaster_natives.get(), coaster_natives.get(), &coaster_can_change_emergency_stop);
    register_native(coaster_class, "getBlockSystemMode", "()I", false, false, 0, coaster_natives.get(), coaster_natives.get(), &coaster_get_block_system_mode);
    register_native(coaster_class, "isEmergencyStop", "()Z", false, false, 0, coaster_natives.get(), coaster_natives.get(), &coaster_is_emergency_stop);
    register_native(coaster_class, "isScriptedOperationMode", "()Z", false, false, 0, coaster_natives.get(), coaster_natives.get(), &coaster_is_scripted_operation_mode);
    register_native(coaster_class, "requestReset", "()V", false, false, 0, coaster_natives.get(), coaster_natives.get(), &coaster_request_reset);
    register_native(coaster_class, "setBlockSystemMode", "(I)Z", false, false, 0, coaster_natives.get(), coaster_natives.get(), &coaster_set_block_system_mode);
    register_native(coaster_class, "setEmergencyStop", "(Z)V", false, false, 0, coaster_natives.get(), coaster_natives.get(), &coaster_set_emergency_stop);
    {
        std::unique_ptr<VMNativeMethod> entry(new Editor_::GetPark());
        register_entry(editor_class, "getPark", "()Lcom/nolimitscoaster/Park;", false, entry);
    }
    register_native_function(entity_class, "getEntityIdForName", "(Lnlvm/lang/String;)I", true, &entity_get_entity_id_for_name);
    register_native_function_in_frame(entity_class, "getEntityIdsForName", "(Lnlvm/lang/String;)[I", true, &entity_get_entity_ids_for_name, 16);
    register_native_function_in_frame(entity_class, "getEntityNameForId", "(I)Lnlvm/lang/String;", true, &entity_get_entity_name_for_id, 16);
    engine::IntrusivePointer experimental_natives(new Experimental());
    register_native_function(experimental_class, "getBoneIndex", "(ILnlvm/lang/String;)I", true, &experimental_get_bone_index);
    register_native(experimental_class, "getMotionSimulatorPitchRoll", "(Lnlvm/math3d/Matrix4x4f;Lnlvm/math3d/Vector3f;)V", true, false, 0, experimental_natives.get(), experimental_natives.get(), &experimental_get_motion_simulator_pitch_roll);
    register_native_function(experimental_class, "getSeatCount", "(III)I", true, &experimental_get_seat_count);
    register_native_function(experimental_class, "getTelemetryCustomBool", "(I)I", true, &experimental_get_telemetry_custom_bool);
    register_native_function(experimental_class, "getTelemetryCustomFloat", "(I)F", true, &experimental_get_telemetry_custom_float);
    register_native(experimental_class, "getVRHandControllers", "(Lnlvm/math3d/Matrix4x4f;Lnlvm/math3d/Matrix4x4f;Lnlvm/math3d/Matrix4x4f;Lnlvm/math3d/Matrix4x4f;Lnlvm/math3d/Vector4f;Lnlvm/math3d/Vector4f;)I", true, false, 0, experimental_natives.get(), experimental_natives.get(), &experimental_get_vr_hand_controllers);
    register_native(experimental_class, "setBoneRotation", "(IILnlvm/math3d/Vector3f;)V", true, false, 0, experimental_natives.get(), experimental_natives.get(), &experimental_set_bone_rotation);
    register_native(experimental_class, "initVCS", "(Lcom/nolimitscoaster/SceneObject;)V", true, false, 0, experimental_natives.get(), experimental_natives.get(), &experimental_init_vcs);
    register_native(experimental_class, "matrixToQuaternion", "(Lnlvm/math3d/Matrix4x4f;Lnlvm/math3d/Vector4f;)V", true, false, 0, experimental_natives.get(), experimental_natives.get(), &experimental_matrix_to_quaternion);
    register_native(experimental_class, "quaternionToMatrix", "(Lnlvm/math3d/Vector4f;Lnlvm/math3d/Matrix4x4f;)V", true, false, 0, experimental_natives.get(), experimental_natives.get(), &experimental_quaternion_to_matrix);
    register_native_function(experimental_class, "updateVCSTex", "(Lcom/nolimitscoaster/SceneObject;[BII[B)V", true, &experimental_update_vcs_tex);
    register_native_function(experimental_class, "updateVCSAudio", "(Lcom/nolimitscoaster/SceneObject;IBBB)V", true, &experimental_update_vcs_audio);
    register_native(experimental_class, "slerpShortestArc", "(Lnlvm/math3d/Vector4f;FLnlvm/math3d/Vector4f;Lnlvm/math3d/Vector4f;)V", true, false, 0, experimental_natives.get(), experimental_natives.get(), &experimental_slerp_shortest_arc);
    engine::IntrusivePointer external_ride_view_natives(new ExternalRideView());
    register_native(external_ride_view_class, "deactivate", "()V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_deactivate);
    register_native(external_ride_view_class, "isActive", "()Z", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_is_active);
    register_native(external_ride_view_class, "isInWalkMode", "()Z", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_is_in_walk_mode);
    register_native(external_ride_view_class, "setButtonHelpDescription", "(ILnlvm/lang/String;)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_button_help_description);
    register_native(external_ride_view_class, "setCameraMatrix", "(Lnlvm/math3d/Matrix4x4f;)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_camera_matrix);
    register_native(external_ride_view_class, "setEnterWarpPoint", "(Lnlvm/math3d/Vector3f;F)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_enter_warp_point);
    register_native(external_ride_view_class, "setEnterWarpPointAutoActivate", "(Z)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_enter_warp_point_auto_activate);
    register_native(external_ride_view_class, "setEnterWarpPointEnabled", "(Z)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_enter_warp_point_enabled);
    register_native(external_ride_view_class, "setLabel", "(Lnlvm/lang/String;)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_label);
    register_native(external_ride_view_class, "setClampAnglesEnabled", "(Z)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_clamp_angles_enabled);
    register_native(external_ride_view_class, "setMorphingEnabled", "(Z)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_morphing_enabled);
    register_native(external_ride_view_class, "getCurrentCarIndex", "(I)I", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_get_current_car_index);
    register_native(external_ride_view_class, "setCurrentCarIndex", "(I)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_current_car_index);
    register_native(external_ride_view_class, "getCurrentSeatIndex", "(I)I", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_get_current_seat_index);
    register_native(external_ride_view_class, "setCurrentSeatIndex", "(I)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_current_seat_index);
    register_native(external_ride_view_class, "setExitViewAbsolute", "(Z)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_exit_view_absolute);
    register_native(external_ride_view_class, "setExitViewEnabled", "(Z)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_exit_view_enabled);
    register_native(external_ride_view_class, "setExitViewPosition", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_exit_view_position);
    register_native(external_ride_view_class, "setExitViewLookDirection", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, external_ride_view_natives.get(), external_ride_view_natives.get(), &external_ride_view_set_exit_view_look_direction);
    engine::IntrusivePointer interaction_object_natives(new InteractionObject());
    register_native_function(interaction_object_class, "internCreateInteractionObject", "(Lcom/nolimitscoaster/InteractionObject;I)I", true, &interaction_object_intern_create_interaction_object);
    register_native_function(interaction_object_class, "internMayHaveActionEvents", "()Z", true, &interaction_object_intern_may_have_action_events);
    register_native(interaction_object_class, "internConsumeActionEvent", "(I)Z", true, false, 0, interaction_object_natives.get(), interaction_object_natives.get(), &interaction_object_intern_consume_action_event);
    register_native(interaction_object_class, "isCursorHovering", "()Z", false, false, 0, interaction_object_natives.get(), interaction_object_natives.get(), &interaction_object_is_cursor_hovering);
    register_native(interaction_object_class, "setEnabled", "(Z)V", false, false, 0, interaction_object_natives.get(), interaction_object_natives.get(), &interaction_object_set_enabled);
    register_native(interaction_object_class, "setPosition", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, interaction_object_natives.get(), interaction_object_natives.get(), &interaction_object_set_position);
    register_native(interaction_object_class, "setProcessActionEventsWhenDisabled", "(Z)V", false, false, 0, interaction_object_natives.get(), interaction_object_natives.get(), &interaction_object_set_process_action_events_when_disabled);
    register_native(interaction_object_class, "setRadius", "(F)V", false, false, 0, interaction_object_natives.get(), interaction_object_natives.get(), &interaction_object_set_radius);
    register_native(interaction_object_class, "setActive", "(Z)V", false, false, 0, interaction_object_natives.get(), interaction_object_natives.get(), &interaction_object_set_active);
    engine::IntrusivePointer no_limits_natives(new NoLimits());
    register_native(no_limits_class, "getEditor", "()Lcom/nolimitscoaster/Editor;", true, true, 16, no_limits_natives.get(), no_limits_natives.get(), &no_limits_get_editor);
    register_native(no_limits_class, "getSimulator", "()Lcom/nolimitscoaster/Simulator;", true, true, 16, no_limits_natives.get(), no_limits_natives.get(), &no_limits_get_simulator);
    register_native_function(no_limits_class, "getVersion", "()I", true, &no_limits_get_version);
    register_native_function(no_limits_class, "getVRConnectionState", "()I", true, &no_limits_get_vr_connection_state);
    register_native_function(park_class, "getTerrainVertexDimX", "()I", false, &park_get_terrain_vertex_dim_x);
    register_native_function(park_class, "getTerrainVertexDimY", "()I", false, &park_get_terrain_vertex_dim_y);
    register_native_function(park_class, "getTerrainHeightAtVertex", "(II)F", false, &park_get_terrain_height_at_vertex);
    register_native_function(park_class, "setTerrainHeightAtVertex", "(IIF)V", false, &park_set_terrain_height_at_vertex);
    register_native_function(park_class, "getTerrainHeightsAtVertices", "(IIIIII[[F)V", false, &park_get_terrain_heights_at_vertices);
    register_native_function(park_class, "setTerrainHeightsAtVertices", "([[FIIIIII)V", false, &park_set_terrain_heights_at_vertices);
    engine::IntrusivePointer scene_object_natives(new SceneObject());
    register_native(scene_object_class, "findElementForName", "(Lnlvm/lang/String;)I", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_find_element_for_name);
    register_native(scene_object_class, "findLightForName", "(Lnlvm/lang/String;)I", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_find_light_for_name);
    register_native(scene_object_class, "internGetBooleanParameter", "(Lnlvm/lang/String;)I", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_intern_get_boolean_parameter);
    register_native(scene_object_class, "internGetCoasterParameter", "(Lnlvm/lang/String;)I", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_intern_get_coaster_parameter);
    register_native(scene_object_class, "internGetDoubleParameter", "(Lnlvm/lang/String;)D", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_intern_get_double_parameter);
    register_native(scene_object_class, "internGetIntegerParameter", "(Lnlvm/lang/String;)J", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_intern_get_integer_parameter);
    register_native(scene_object_class, "internGetTrackTriggerParameter", "(Lnlvm/lang/String;)I", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_intern_get_track_trigger_parameter);
    register_native(scene_object_class, "internSetEntityVideoStream", "(ILcom/nolimitscoaster/StreamedVideo;)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_intern_set_entity_video_stream);
    register_native(scene_object_class, "internGetResourcePathForParameterId", "(Lnlvm/lang/String;)Lnlvm/lang/String;", false, true, 16, scene_object_natives.get(), scene_object_natives.get(), &scene_object_intern_get_resource_path_for_parameter_id);
    register_native(scene_object_class, "internGetSpecialTrackParameterCoaster", "(Lnlvm/lang/String;)I", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_intern_get_special_track_parameter_coaster);
    register_native(scene_object_class, "internGetSpecialTrackParameterSpecialTrackIndex", "(Lnlvm/lang/String;I)I", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_intern_get_special_track_parameter_special_track_index);
    register_native(scene_object_class, "internGetBlockParameterCoasterAndSectionId", "(Lnlvm/lang/String;)J", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_intern_get_block_parameter_coaster_and_section_id);
    register_native(scene_object_class, "internGetBlockParameterBlockName", "(Lnlvm/lang/String;)Lnlvm/lang/String;", false, true, 16, scene_object_natives.get(), scene_object_natives.get(), &scene_object_intern_get_block_parameter_block_name);
    register_native(scene_object_class, "getAbsoluteMatrix", "()Lnlvm/math3d/Matrix4x4f;", false, true, 16, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_absolute_matrix);
    register_native(scene_object_class, "getElementCount", "()I", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_element_count);
    register_native(scene_object_class, "getKeyFrameAnimationTime", "()D", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_key_frame_animation_time);
    register_native(scene_object_class, "getLightCount", "()I", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_light_count);
    register_native(scene_object_class, "getMatrix", "(Lnlvm/math3d/Matrix4x4f;)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_matrix_into);
    register_native(scene_object_class, "getMatrix", "()Lnlvm/math3d/Matrix4x4f;", false, true, 16, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_matrix);
    register_native(scene_object_class, "getMaxKeyFrameAnimationTime", "()D", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_max_key_frame_animation_time);
    register_native(scene_object_class, "getName", "()Lnlvm/lang/String;", false, true, 16, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_name);
    register_native(scene_object_class, "getRotation", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_rotation_into);
    register_native(scene_object_class, "getRotation", "()Lnlvm/math3d/Vector3f;", false, true, 16, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_rotation);
    register_native(scene_object_class, "getScale", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_scale_into);
    register_native(scene_object_class, "getScale", "()Lnlvm/math3d/Vector3f;", false, true, 16, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_scale);
    register_native(scene_object_class, "getStringParameter", "(Lnlvm/lang/String;)Lnlvm/lang/String;", false, true, 16, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_string_parameter);
    register_native(scene_object_class, "getTranslation", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_translation_into);
    register_native(scene_object_class, "getTranslation", "()Lnlvm/math3d/Vector3f;", false, true, 16, scene_object_natives.get(), scene_object_natives.get(), &scene_object_get_translation);
    register_native(scene_object_class, "setElementsVisible", "(Z)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_set_elements_visible);
    register_native(scene_object_class, "setEntityColor", "(Lnlvm/math3d/Vector4f;)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_set_entity_color);
    register_native(scene_object_class, "setEntityColor", "(ILnlvm/math3d/Vector4f;)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_set_entity_color_at);
    register_native(scene_object_class, "setKeyFrameAnimationTime", "(D)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_set_key_frame_animation_time);
    register_native(scene_object_class, "setMatrix", "(Lnlvm/math3d/Matrix4x4f;)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_set_matrix);
    register_native(scene_object_class, "setRotation", "(FFF)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_set_rotation_components);
    register_native(scene_object_class, "setRotation", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_set_rotation);
    register_native(scene_object_class, "setScale", "(FFF)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_set_scale_components);
    register_native(scene_object_class, "setScale", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_set_scale);
    register_native(scene_object_class, "setTranslation", "(FFF)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_set_translation_components);
    register_native(scene_object_class, "setTranslation", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_natives.get(), scene_object_natives.get(), &scene_object_set_translation);
    engine::IntrusivePointer scene_object_element_natives(new SceneObjectElement());
    register_native(scene_object_element_class, "getAbsoluteMatrix", "()Lnlvm/math3d/Matrix4x4f;", false, true, 16, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_get_absolute_matrix);
    register_native(scene_object_element_class, "getAbsoluteTranslation", "()Lnlvm/math3d/Vector3f;", false, true, 16, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_get_absolute_translation);
    register_native(scene_object_element_class, "getEntityColor", "(ILnlvm/math3d/Vector4f;)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_get_entity_color);
    register_native(scene_object_element_class, "getMatrix", "()Lnlvm/math3d/Matrix4x4f;", false, true, 16, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_get_matrix);
    register_native(scene_object_element_class, "getName", "()Lnlvm/lang/String;", false, true, 16, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_get_name);
    register_native(scene_object_element_class, "setAutospriteRotationAngle", "(F)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_autosprite_rotation_angle);
    register_native(scene_object_element_class, "setEntityColor", "(Lnlvm/math3d/Vector4f;)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_entity_color);
    register_native(scene_object_element_class, "setEntityColor", "(ILnlvm/math3d/Vector4f;)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_entity_color_at);
    register_native(scene_object_element_class, "setMatrix", "(Lnlvm/math3d/Matrix4x4f;)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_matrix);
    register_native(scene_object_element_class, "setRotation", "(FFF)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_rotation_euler);
    register_native(scene_object_element_class, "setRotation", "(FFFF)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_rotation_axis_angle);
    register_native(scene_object_element_class, "setScale", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_scale);
    register_native(scene_object_element_class, "setScale", "(FFF)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_scale_components);
    register_native(scene_object_element_class, "setTranslation", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_translation);
    register_native(scene_object_element_class, "setTranslation", "(FFF)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_translation_components);
    register_native(scene_object_element_class, "setTextureAnimationIndex", "(I)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_texture_animation_index);
    register_native(scene_object_element_class, "setVisible", "(Z)V", false, false, 0, scene_object_element_natives.get(), scene_object_element_natives.get(), &scene_object_element_set_visible);
    engine::IntrusivePointer scene_object_light_natives(new SceneObjectLight());
    register_native(scene_object_light_class, "getColor", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_get_color);
    register_native(scene_object_light_class, "getColorLinear", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_get_color_linear);
    register_native(scene_object_light_class, "getName", "()Lnlvm/lang/String;", false, true, 16, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_get_name);
    register_native(scene_object_light_class, "isEnabled", "()Z", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_is_enabled);
    register_native(scene_object_light_class, "getIntensity", "()F", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_get_intensity);
    register_native(scene_object_light_class, "setColor", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_set_color);
    register_native(scene_object_light_class, "setColorLinear", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_set_color_linear);
    register_native(scene_object_light_class, "setColor", "(FFF)V", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_set_color_components);
    register_native(scene_object_light_class, "setColorLinear", "(FFF)V", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_set_color_linear_components);
    register_native(scene_object_light_class, "setEnabled", "(Z)V", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_set_enabled);
    register_native(scene_object_light_class, "setPosition", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_set_position);
    register_native(scene_object_light_class, "setSpotDirection", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_set_spot_direction);
    register_native(scene_object_light_class, "setSpotUpVector", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, scene_object_light_natives.get(), scene_object_light_natives.get(), &scene_object_light_set_spot_up_vector);
    register_native_function(script_class, "internDetectIfOnLateUpdateIsImplemented", "()Z", false, &script_intern_detect_if_on_late_update_is_implemented);
    register_native(script_class, "internGetCurSimulationTickSec", "()F", true, false, 0, nullptr, nullptr, &script_intern_get_cur_simulation_tick_sec);
    register_native_function_in_frame(script_class, "internGetResourcePathForId", "(Lnlvm/lang/String;)Lnlvm/lang/String;", false, &script_intern_get_resource_path_for_id, 16);
    register_native_function(script_class, "internGetResourcesFromState", "()V", false, &script_intern_get_resources_from_state);
    register_native_function(script_class, "resolveParentEntityId", "()I", false, &script_resolve_parent_entity_id);
    register_native_function(script_class, "resolveMyEntityId", "()I", false, &script_resolve_my_entity_id);
    register_native(script_class, "waitUntilNextFrame", "()I", true, false, 0, nullptr, nullptr, &script_wait_until_next_frame);
    register_native_function_in_frame(script_class, "waitMilliseconds", "(I)V", false, &script_wait_milliseconds, 16);
    register_native_function_in_frame(script_class, "waitSeconds", "(I)V", false, &script_wait_seconds, 16);
    register_native_function_in_frame(script_class, "yield", "()V", false, &script_yield, 16);
    register_native_function(section_class, "internSetSectionNodeState", "(IIII)I", true, &section_intern_set_section_node_state);
    register_native_function(section_class, "internGetSectionNodeState", "(IIII)I", true, &section_intern_get_section_node_state);
    register_native_function(section_class, "internGetSectionNodeStateDouble", "(IIID)D", true, &section_intern_get_section_node_state_double);
    engine::IntrusivePointer simulator_natives(new Simulator());
    register_native(simulator_class, "getFieldOfViewXAngle", "()F", false, false, 0, simulator_natives.get(), simulator_natives.get(), &simulator_get_field_of_view_x_angle);
    register_native(simulator_class, "getFieldOfViewYAngle", "()F", false, false, 0, simulator_natives.get(), simulator_natives.get(), &simulator_get_field_of_view_y_angle);
    register_native(simulator_class, "getViewPos", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, simulator_natives.get(), simulator_natives.get(), &simulator_get_view_position);
    register_native(simulator_class, "getViewMatrix", "(Lnlvm/math3d/Matrix4x4f;)V", false, false, 0, simulator_natives.get(), simulator_natives.get(), &simulator_get_view_matrix);
    register_native_function(simulator_class, "getTerrainHeight", "(FF)F", false, &simulator_get_terrain_height);
    register_native(simulator_class, "getTerrainHeightAndNormalApprox", "(FFLnlvm/math3d/Vector3f;)F", false, false, 0, simulator_natives.get(), simulator_natives.get(), &simulator_get_terrain_height_and_normal_approx);
    register_native(simulator_class, "getTerrainHeightAndNormal", "(FFZLnlvm/math3d/Vector3f;)F", false, false, 0, simulator_natives.get(), simulator_natives.get(), &simulator_get_terrain_height_and_normal);
    register_native_function(simulator_class, "getCurAbsSimulationTimeSec", "()D", false, &simulator_get_cur_abs_simulation_time_sec);
    register_native_function(simulator_class, "getCurSimulationTickSec", "()F", false, &simulator_get_cur_simulation_tick_sec);
    register_native_function(simulator_class, "getCurSimulationSpeed", "()F", false, &simulator_get_cur_simulation_speed);
    register_native_function(simulator_class, "getCurUnscaledTickSec", "()F", false, &simulator_get_cur_unscaled_tick_sec);
    register_native_function(simulator_class, "getCurWindSpeed", "()F", false, &simulator_get_cur_wind_speed);
    register_native_function(simulator_class, "getCurWindAzimuth", "()F", false, &simulator_get_cur_wind_azimuth);
    register_native_function(simulator_class, "getCurSunAzimuth", "()F", false, &simulator_get_cur_sun_azimuth);
    register_native_function(simulator_class, "getCurSunElevation", "()F", false, &simulator_get_cur_sun_elevation);
    register_native_function(simulator_class, "getCurTimeOfDay", "()F", false, &simulator_get_cur_time_of_day);
    register_native_function(simulator_class, "setCurTimeOfDay", "(F)V", false, &simulator_set_cur_time_of_day);
    register_native_function_in_frame(simulator_class, "registerAsFrameListener", "()V", false, &simulator_register_as_frame_listener, 16);
    register_native_function_in_frame(simulator_class, "unregisterAsFrameListener", "()V", false, &simulator_unregister_as_frame_listener, 16);
    register_native(simulator_class, "internFindNearestCoasterTrack", "(Lnlvm/math3d/Vector3f;FLcom/nolimitscoaster/TrackPos;)Z", false, false, 0, simulator_natives.get(), simulator_natives.get(), &simulator_intern_find_nearest_coaster_track);
    register_native_function(simulator_class, "internCreateExternalRideView", "(Lnlvm/lang/Object;)I", false, &simulator_intern_create_external_ride_view);
    register_native_function(simulator_class, "isPaused", "()Z", false, &simulator_is_paused);
    register_native(simulator_class, "isViewerInsideSphere", "(Lnlvm/math3d/Vector3f;F)Z", false, false, 0, simulator_natives.get(), simulator_natives.get(), &simulator_is_viewer_inside_sphere);
    register_native_function(simulator_class, "setRainIntensity", "(F)V", false, &simulator_set_rain_intensity);
    register_native_function(simulator_class, "getRainIntensity", "()F", false, &simulator_get_rain_intensity);
    register_native_function(simulator_class, "setSnowIntensity", "(F)V", false, &simulator_set_snow_intensity);
    register_native_function(simulator_class, "getSnowIntensity", "()F", false, &simulator_get_snow_intensity);
    register_native_function(simulator_class, "setFogIntensity", "(F)V", false, &simulator_set_fog_intensity);
    register_native_function(simulator_class, "getFogIntensity", "()F", false, &simulator_get_fog_intensity);
    register_native_function(simulator_class, "setWindIntensity", "(F)V", false, &simulator_set_wind_intensity);
    register_native_function(simulator_class, "getWindIntensity", "()F", false, &simulator_get_wind_intensity);
    register_native_function(simulator_class, "setOvercastIntensity", "(F)V", false, &simulator_set_overcast_intensity);
    register_native_function(simulator_class, "getOvercastIntensity", "()F", false, &simulator_get_overcast_intensity);
    register_native_function(simulator_class, "setCloudIntensity", "(F)V", false, &simulator_set_cloud_intensity);
    register_native_function(simulator_class, "getCloudIntensity", "()F", false, &simulator_get_cloud_intensity);
    register_native_function(simulator_class, "setThunderIntensity", "(F)V", false, &simulator_set_thunder_intensity);
    register_native_function(simulator_class, "getThunderIntensity", "()F", false, &simulator_get_thunder_intensity);
    register_native_function(simulator_class, "getCoasterCount", "()I", false, &simulator_get_coaster_count);
    register_native_function(simulator_class, "internIsCoaster", "(I)Z", true, &simulator_intern_is_coaster);
    register_native_function(simulator_class, "internIsSCO", "(I)Z", true, &simulator_intern_is_sco);
    register_native_function(simulator_class, "internIsTrackTrigger", "(I)Z", true, &simulator_intern_is_track_trigger);
    register_native_function(simulator_class, "internGetCoasterAt", "(I)I", false, &simulator_intern_get_coaster_at);
    register_native_function_in_frame(simulator_class, "internGetSceneObjectEntityIdsForUniqueIdentifier", "(Lnlvm/lang/String;)[I", true, &simulator_intern_get_scene_object_entity_ids_for_unique_identifier, 16);
    register_native_function(simulator_class, "deleteGameState", "(Lnlvm/lang/String;)V", false, &simulator_delete_game_state);
    register_native_function(simulator_class, "saveGameState", "(Lnlvm/lang/String;[B)V", false, &simulator_save_game_state);
    register_native_function_in_frame(simulator_class, "loadGameState", "(Lnlvm/lang/String;)[B", false, &simulator_load_game_state, 16);
    engine::IntrusivePointer special_track_natives(new SpecialTrack());
    register_native(special_track_class, "canChangeSwitchDirection", "()Z", false, false, 0, special_track_natives.get(), special_track_natives.get(), &special_track_can_change_switch_direction);
    register_native(special_track_class, "canChangeManualSwitchDirection", "()Z", false, false, 0, special_track_natives.get(), special_track_natives.get(), &special_track_can_change_manual_switch_direction);
    register_native(special_track_class, "getNumberOfSwitchDirections", "()I", false, false, 0, special_track_natives.get(), special_track_natives.get(), &special_track_get_number_of_switch_directions);
    register_native(special_track_class, "getMoveableBranchCount", "()I", false, false, 0, special_track_natives.get(), special_track_natives.get(), &special_track_get_moveable_branch_count);
    register_native(special_track_class, "getMoveableBranchMatrix", "(I)Lnlvm/math3d/Matrix4x4f;", false, true, 16, special_track_natives.get(), special_track_natives.get(), &special_track_get_moveable_branch_matrix);
    register_native(special_track_class, "getSetSwitchDirection", "()I", false, false, 0, special_track_natives.get(), special_track_natives.get(), &special_track_get_set_switch_direction);
    register_native(special_track_class, "getSwitchDirection", "()I", false, false, 0, special_track_natives.get(), special_track_natives.get(), &special_track_get_switch_direction);
    register_native(special_track_class, "getSwitchTime", "()F", false, false, 0, special_track_natives.get(), special_track_natives.get(), &special_track_get_switch_time);
    register_native(special_track_class, "getVisibleSwitchState", "()F", false, false, 0, special_track_natives.get(), special_track_natives.get(), &special_track_get_visible_switch_state);
    register_native(special_track_class, "setCanManualSwitchDirection", "(Z)V", false, false, 0, special_track_natives.get(), special_track_natives.get(), &special_track_set_can_manual_switch_direction);
    register_native(special_track_class, "setManualSwitchDirection", "(I)Z", false, false, 0, special_track_natives.get(), special_track_natives.get(), &special_track_set_manual_switch_direction);
    register_native(special_track_class, "setSwitchDirection", "(I)Z", false, false, 0, special_track_natives.get(), special_track_natives.get(), &special_track_set_switch_direction);
    engine::IntrusivePointer static_sound_natives(new StaticSound());
    register_native_function(static_sound_class, "getLength", "()D", false, &static_sound_get_length);
    register_native_function_in_frame(static_sound_class, "loadFromResourceId", "(Lnlvm/lang/String;I)Lcom/nolimitscoaster/StaticSound;", true, &static_sound_load_from_resource_id, 16);
    register_native_function_in_frame(static_sound_class, "internLoadFromFile", "(Lnlvm/lang/String;IZ)Lcom/nolimitscoaster/StaticSound;", true, &static_sound_intern_load_from_file, 16);
    register_native_function(static_sound_class, "play", "()V", false, &static_sound_play);
    register_native_function(static_sound_class, "playLoop", "()V", false, &static_sound_play_loop);
    register_native_function(static_sound_class, "stop", "()V", false, &static_sound_stop);
    register_native_function(static_sound_class, "stopFaded", "(F)V", false, &static_sound_stop_faded);
    register_native_function(static_sound_class, "setAmbientMode", "(Z)V", false, &static_sound_set_ambient_mode);
    register_native_function(static_sound_class, "setGain", "(F)V", false, &static_sound_set_gain);
    register_native_function(static_sound_class, "setGainFaded", "(FF)V", false, &static_sound_set_gain_faded);
    register_native_function(static_sound_class, "setPitch", "(F)V", false, &static_sound_set_pitch);
    register_native_function(static_sound_class, "setDopplerMode", "(Z)V", false, &static_sound_set_doppler_mode);
    register_native_function(static_sound_class, "setDistanceParameters", "(FF)V", false, &static_sound_set_distance_parameters);
    register_native_function(static_sound_class, "setEnvironmentMode", "(I)V", false, &static_sound_set_environment_mode);
    register_native(static_sound_class, "setPosition", "(Lnlvm/math3d/Vector3f;)V", false, false, 0, static_sound_natives.get(), static_sound_natives.get(), &static_sound_set_position);
    register_native(static_sound_class, "setPosition", "(FFF)V", false, false, 0, static_sound_natives.get(), static_sound_natives.get(), &static_sound_set_position_components);
    register_native_function_in_frame(streamed_sound_class, "loadFromResourceId", "(Lnlvm/lang/String;)Lcom/nolimitscoaster/StreamedSound;", true, &streamed_sound_load_from_resource_id, 16);
    register_native_function_in_frame(streamed_sound_class, "internLoadFromFile", "(Lnlvm/lang/String;Z)Lcom/nolimitscoaster/StreamedSound;", true, &streamed_sound_intern_load_from_file, 16);
    register_native_function(streamed_sound_class, "play", "()V", false, &streamed_sound_play);
    register_native_function(streamed_sound_class, "playLoop", "()V", false, &streamed_sound_play_loop);
    register_native_function(streamed_sound_class, "stop", "()V", false, &streamed_sound_stop);
    register_native_function(streamed_sound_class, "stopFaded", "(F)V", false, &streamed_sound_stop_faded);
    register_native_function(streamed_sound_class, "setGain", "(F)V", false, &streamed_sound_set_gain);
    register_native_function(streamed_sound_class, "setGainFaded", "(FF)V", false, &streamed_sound_set_gain_faded);
    register_native_function(streamed_sound_class, "getStreamingPosition", "()D", false, &streamed_sound_get_streaming_position);
    register_native_function_in_frame(streamed_video_class, "internLoadFromFile", "(Lnlvm/lang/String;Z)Lcom/nolimitscoaster/StreamedVideo;", true, &streamed_video_intern_load_from_file, 16);
    register_native_function(streamed_video_class, "play", "()V", false, &streamed_video_play);
    register_native_function(streamed_video_class, "playLoop", "()V", false, &streamed_video_play_loop);
    register_native_function(streamed_video_class, "stop", "()V", false, &streamed_video_stop);
    register_native_function(streamed_video_class, "setAudioGain", "(F)V", false, &streamed_video_set_audio_gain);
    register_native_function(streamed_video_class, "getStreamingPosition", "()D", false, &streamed_video_get_streaming_position);
    register_native_function(tools_class, "cubicRamp", "(D)D", true, &tools_cubic_ramp);
    register_native_function_in_frame(tools_class, "internLoadTextFile", "(Lnlvm/lang/String;Z)Lnlvm/lang/String;", true, &tools_intern_load_text_file, 16);
    register_native_function(tools_class, "lerp", "(FFF)F", true, &tools_lerp_float);
    register_native_function(tools_class, "lerp", "(DDD)D", true, &tools_lerp_double);
    register_native_function_in_frame(tools_class, "loadTextFileFromResourceId", "(Lnlvm/lang/String;)Lnlvm/lang/String;", true, &tools_load_text_file_from_resource_id, 16);
    register_native_function_in_frame(tools_class, "internLoadBinaryFile", "(Lnlvm/lang/String;Z)[B", true, &tools_intern_load_binary_file, 16);
    register_native_function_in_frame(tools_class, "loadBinaryFileFromResourceId", "(Lnlvm/lang/String;)[B", true, &tools_load_binary_file_from_resource_id, 16);
    {
        std::unique_ptr<VMNativeMethod> entry(new Tools_::MatrixToPitchHeadBankPosScale());
        register_entry(tools_class, "matrixToPitchHeadBankPosScale", "(Lnlvm/math3d/Matrix4x4f;Lnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;)V", true, entry);
    }
    register_native_function(tools_class, "perlinNoise", "(FFF)F", true, &tools_perlin_noise);
    register_native_function(tools_class, "quinticRamp", "(D)D", true, &tools_quintic_ramp);
    register_native_function(tools_class, "switchRampC1", "(DDDD)D", true, &tools_switch_ramp_c1);
    register_native_function(tools_class, "switchRampC2", "(DDDD)D", true, &tools_switch_ramp_c2);
    {
        std::unique_ptr<VMNativeMethod> entry(new Tools_::ConvertToLinearFromSrgb<false>());
        register_entry(tools_class, "convertToLinearFromSRGB", "(Lnlvm/math3d/Vector3f;F)V", true, entry);
    }
    {
        std::unique_ptr<VMNativeMethod> entry(new Tools_::ConvertToLinearFromSrgb<true>());
        register_entry(tools_class, "convertToLinearFromSRGB", "(Lnlvm/math3d/Vector4f;F)V", true, entry);
    }
    engine::IntrusivePointer track_pos_natives(new TrackPos());
    register_native(track_pos_class, "internGetCenterRailsPos", "(IIDLnlvm/math3d/Vector3f;)V", true, false, 0, track_pos_natives.get(), track_pos_natives.get(), &track_pos_intern_get_center_rails_pos);
    register_native(track_pos_class, "internGetCenterRailsMatrix", "(IID[F)V", true, false, 0, track_pos_natives.get(), track_pos_natives.get(), &track_pos_intern_get_center_rails_matrix);
    register_native(track_pos_class, "internMoveOnCenterRails", "(D)V", false, false, 0, track_pos_natives.get(), track_pos_natives.get(), &track_pos_intern_move_on_center_rails);
    engine::IntrusivePointer track_trigger_natives(new TrackTrigger());
    register_native(track_trigger_class, "getName", "()Lnlvm/lang/String;", false, true, 16, track_trigger_natives.get(), track_trigger_natives.get(), &track_trigger_get_name);
    register_native_function(track_trigger_class, "internGetCoasterEventCount", "(I)I", true, &track_trigger_intern_get_coaster_event_count);
    register_native(track_trigger_class, "internGetCoasterEvent", "(IILcom/nolimitscoaster/EntityMessage;)Z", true, false, 0, track_trigger_natives.get(), track_trigger_natives.get(), &track_trigger_intern_get_coaster_event);
    register_native_function(track_trigger_class, "nativeFindCoasterParentId", "(I)I", true, &track_trigger_native_find_coaster_parent_id);
    register_native_function(track_trigger_class, "nativeAddTrackTriggerAtPositionWithOffset", "(IIDD)I", true, &track_trigger_native_add_track_trigger_at_position_with_offset);
    engine::IntrusivePointer train_natives(new Train());
    register_native(train_class, "getBogieCount", "()I", false, false, 0, train_natives.get(), train_natives.get(), &train_get_bogie_count);
    register_native(train_class, "getBogieMatrix", "(ILnlvm/math3d/Matrix4x4f;)V", false, false, 0, train_natives.get(), train_natives.get(), &train_get_bogie_matrix);
    register_native(train_class, "getBogieOrientationAndPosition", "(ILnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;)V", false, false, 0, train_natives.get(), train_natives.get(), &train_get_bogie_orientation_and_position);
    register_native(train_class, "getCarCount", "()I", false, false, 0, train_natives.get(), train_natives.get(), &train_get_car_count);
    register_native(train_class, "getCarMatrix", "(ILnlvm/math3d/Matrix4x4f;)V", false, false, 0, train_natives.get(), train_natives.get(), &train_get_car_matrix);
    register_native(train_class, "getCarOrientationAndPosition", "(ILnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;Lnlvm/math3d/Vector3f;)V", false, false, 0, train_natives.get(), train_natives.get(), &train_get_car_orientation_and_position);
    register_native(train_class, "getOnboardStreamedSound", "()Lcom/nolimitscoaster/StreamedSound;", false, true, 16, train_natives.get(), train_natives.get(), &train_get_onboard_streamed_sound);
    register_native(train_class, "getSpeed", "()D", false, false, 0, train_natives.get(), train_natives.get(), &train_get_speed);
    register_native(train_class, "getHarnessState", "()F", false, false, 0, train_natives.get(), train_natives.get(), &train_get_harness_state);
    register_native(train_class, "isLashedToTrack", "()Z", false, false, 0, train_natives.get(), train_natives.get(), &train_is_lashed_to_track);
    register_native(train_class, "setLashedToTrack", "(Z)V", false, false, 0, train_natives.get(), train_natives.get(), &train_set_lashed_to_track);
    register_native(train_class, "setOnboardStreamedSound", "(Lcom/nolimitscoaster/StreamedSound;)V", false, false, 0, train_natives.get(), train_natives.get(), &train_set_onboard_streamed_sound);
    initialize_native_type_ids();
}

template <bool with_alpha>
nativemethods::com::nolimitscoaster::Tools_::ConvertToLinearFromSrgb<with_alpha>::ConvertToLinearFromSrgb() {
    initialize_native_fields(vector3f_fields);
    vector4f_fields.initialize();
}

}
