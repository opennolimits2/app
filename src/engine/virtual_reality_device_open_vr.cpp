#include "engine/virtual_reality_device_open_vr.hpp"

#include "engine/engine_option.hpp"
#include "engine/log_function.hpp"
#include "engine/pixel_format.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/system.hpp"
#include "engine/texture.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <memory>
#include <string>
#include <utility>

namespace engine {
namespace {
constexpr float DEFAULT_EYE_TANGENT = 0.25534192f;
constexpr TextureFlag loading_texture_flags = TextureFlag::srgb;

enum class VirtualRealityEvent : std::int32_t {
    none = 1,
    quit_requested = 3,
    audio_settings_changed = 4,
};
constexpr auto SKYBOX_FACE_COUNT = 6;

void* texture_handle(std::uint64_t texture_name) {
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(texture_name));
}

void apply_stick_dead_zone(Vector2<float>& stick) {
    auto const squared_x = stick.x * stick.x;
    auto const squared_y = stick.y * stick.y;
    auto const squared_length = squared_x + squared_y;
    if (squared_length != 0.0f && 0.057456084f > squared_length) {
        stick = {};
    }
}

void swap_inverted_tangents(Vector4<float>& tangents, char const* message) {
    if (!(0.0f > tangents.z && tangents.w > 0.0f)) {
        return;
    }
    leveled_log()(LogLevel::system, "%s\n", message);
    std::swap(tangents.z, tangents.w);
}

Vector4<float> absolute_tangents(Vector4<float> const& tangents) {
    return {.x = std::fabs(tangents.x), .y = std::fabs(tangents.y), .z = std::fabs(tangents.z), .w = std::fabs(tangents.w)};
}
}

std::unique_ptr<VirtualRealityDevice> VirtualRealityDeviceOpenVR::create(FilePath const& manifest_path) {
    std::string manifest_text;
    manifest_path.get_text(manifest_text);
    return std::make_unique<VirtualRealityDeviceOpenVR>(manifest_text.c_str());
}

VirtualRealityDeviceOpenVR::VirtualRealityDeviceOpenVR(char const* manifest_path) {
    head_to_eye[0] = Matrix4x3rm<float>::identity();
    head_to_eye[1] = Matrix4x3rm<float>::identity();
    if (manifest_path != nullptr) {
        action_manifest_path.assign(manifest_path);
    }
}

VirtualRealityDeviceOpenVR::~VirtualRealityDeviceOpenVR() {
    if (initialized) {
        leveled_log()(LogLevel::detail, "%s", "OpenVR: Shutdown\n");
        set_performance_hud(false);
        stop_thread();
        if (overlay != nullptr && overlay_handle != vr::k_ulOverlayHandleInvalid) {
            auto const destroy_error = overlay->DestroyOverlay(overlay_handle);
            if (destroy_error != vr::VROverlayError_None) {
                log_overlay_error(destroy_error, "");
            }
            overlay_handle = vr::k_ulOverlayHandleInvalid;
        }
        System::sleep(1000u);
        vr::VR_Shutdown();
        leveled_log()(LogLevel::detail, "%s", "OpenVR: Finished Shutdown\n");
        system = nullptr;
        compositor = nullptr;
        render_models = nullptr;
        settings = nullptr;
        chaperone = nullptr;
        input = nullptr;
        overlay = nullptr;
    }
}

char const* VirtualRealityDeviceOpenVR::name() const {
    return "OpenVR";
}

VirtualRealityDeviceType VirtualRealityDeviceOpenVR::device_type() const {
    return VirtualRealityDeviceType::open_vr;
}

bool VirtualRealityDeviceOpenVR::detect() {
    leveled_log()(LogLevel::detail, "%s", "OpenVR: IsHmdPresent: ");
    auto const hmd_present = vr::VR_IsHmdPresent();
    log_at_level(LogLevel::system)("%d\n", static_cast<std::int32_t>(hmd_present));
    leveled_log()(LogLevel::detail, "%s", "OpenVR: IsRuntimeInstalled: ");
    log_at_level(LogLevel::system)("%d\n", static_cast<std::int32_t>(vr::VR_IsRuntimeInstalled()));
    return hmd_present;
}

bool VirtualRealityDeviceOpenVR::open(std::string* error, bool) {
    error->clear();
    if (system != nullptr) {
        return true;
    }
    vive_mv_model = false;
    open_composite_runtime = false;
    leveled_log()(LogLevel::detail, "%s", "OpenVR: init...\n");
    vr::EVRInitError init_error = vr::VRInitError_None;
    auto* const initialized_system = vr::VR_Init(&init_error, vr::VRApplication_Scene);
    initialized = true;
    if (initialized_system == nullptr) {
        auto const* const description = vr::VR_GetVRInitErrorAsEnglishDescription(init_error);
        if (description != nullptr) {
            log_at_level(LogLevel::detail)("OpenVR: %s\n", description);
            error->assign(description);
        } else {
            error->assign("Unknown error code");
        }
        return system != nullptr;
    }
    system = initialized_system;
    auto const fail = [&](char const* message) {
        error->assign(message);
        system = nullptr;
        compositor = nullptr;
        render_models = nullptr;
        settings = nullptr;
        chaperone = nullptr;
        input = nullptr;
        overlay = nullptr;
        return system != nullptr;
    };
    compositor = vr::VRCompositor();
    if (compositor == nullptr) {
        return fail("IVRCompositor not available");
    }
    settings = vr::VRSettings();
    if (settings == nullptr) {
        return fail("IVRSettings not available");
    }
    chaperone = vr::VRChaperone();
    if (chaperone == nullptr) {
        return fail("IVRChaperone not available");
    }
    input = vr::VRInput();
    if (input == nullptr) {
        return fail("IVRInput not available");
    }
    overlay = vr::VROverlay();
    if (overlay == nullptr) {
        return fail("IVROverlay not available");
    }
    if (!action_manifest_path.empty()) {
        auto const manifest_error = input->SetActionManifestPath(action_manifest_path.c_str());
        if (manifest_error != vr::VRInputError_None) {
            if (manifest_error == vr::VRInputError_MismatchedActionManifest) {
                log_at_level(LogLevel::warning)("OpenVR Action Manifest Mismatch detected\n");
            } else {
                log_at_level(LogLevel::warning)("OpenVR Error while setting Action Manifest: %d\n", static_cast<std::int32_t>(manifest_error));
            }
        }
    }
    input->GetActionSetHandle("/actions/default", &action_set);
    auto const request_action = [&](char const* action_name, vr::VRActionHandle_t& handle) {
        handle = vr::k_ulInvalidActionHandle;
        auto const action_error = input->GetActionHandle(action_name, &handle);
        if (action_error != vr::VRInputError_None || handle == vr::k_ulInvalidActionHandle) {
            log_at_level(LogLevel::error)("OpenVR: cannot get action handle for %s (ErrCode=%d)\n", action_name, static_cast<std::int32_t>(action_error));
        }
    };
    request_action("/actions/default/in/hand_left", hands[0].pose);
    request_action("/actions/default/in/hand_right", hands[1].pose);
    request_action("/actions/default/in/lefttrigger", triggers[0]);
    request_action("/actions/default/in/righttrigger", triggers[1]);
    request_action("/actions/default/in/left2dinput", sticks[0]);
    request_action("/actions/default/in/right2dinput", sticks[1]);
    request_action("/actions/default/in/openmenu", open_menu);
    request_action("/actions/default/in/recentervr", recenter_view);
    request_action("/actions/default/in/nextseat", next_seat);
    request_action("/actions/default/in/nextcar", next_car);
    request_action("/actions/default/in/nexttrain", next_train);
    request_action("/actions/default/in/enterexitride", enter_exit_ride);
    request_action("/actions/default/in/changeviewmode", change_view_mode);
    request_action("/actions/default/in/handskeletonleft", hands[0].skeleton);
    request_action("/actions/default/in/handskeletonright", hands[1].skeleton);
    request_action("/actions/default/out/haptic_left", hands[0].haptic);
    request_action("/actions/default/out/haptic_right", hands[1].haptic);
    {
        std::string model_number;
        log_at_level(LogLevel::system)("OpenVR: RuntimeVersion: %s\n", system->GetRuntimeVersion());
        model_number = string_property(vr::k_unTrackedDeviceIndex_Hmd, vr::Prop_ModelNumber_String, nullptr);
        log_at_level(LogLevel::system)("OpenVR: ModelNumber: %s\n", model_number.c_str());
        if (model_number == "Vive MV") {
            vive_mv_model = true;
        }
        if (open_composite_runtime) {
            log_at_level(LogLevel::detail)("OpenVR: OpenComposite detected.\n");
        }
    }
    std::uint32_t recommended_width = 0;
    std::uint32_t recommended_height = 0;
    system->GetRecommendedRenderTargetSize(&recommended_width, &recommended_height);
    gui::Size const recommended_size = {.width = static_cast<std::int32_t>(recommended_width), .height = static_cast<std::int32_t>(recommended_height)};
    log_at_level(LogLevel::system)("OpenVR: Recommended RT Size: %d %d\n", recommended_size.width, recommended_size.height);
    set_render_target_size(&recommended_size);
    Vector4<float> left_tangents = {.x = DEFAULT_EYE_TANGENT, .y = DEFAULT_EYE_TANGENT, .z = DEFAULT_EYE_TANGENT, .w = DEFAULT_EYE_TANGENT};
    Vector4<float> right_tangents = left_tangents;
    system->GetProjectionRaw(vr::Eye_Left, &left_tangents.x, &left_tangents.y, &left_tangents.z, &left_tangents.w);
    system->GetProjectionRaw(vr::Eye_Right, &right_tangents.x, &right_tangents.y, &right_tangents.z, &right_tangents.w);
    log_at_level(LogLevel::system)("OpenVR: Using EyeFovL: L=%f R=%f T=%f B=%f\n", static_cast<double>(left_tangents.x), static_cast<double>(left_tangents.y),
                               static_cast<double>(left_tangents.z), static_cast<double>(left_tangents.w));
    log_at_level(LogLevel::system)("OpenVR: Using EyeFovR: L=%f R=%f T=%f B=%f\n", static_cast<double>(right_tangents.x),
                               static_cast<double>(right_tangents.y), static_cast<double>(right_tangents.z), static_cast<double>(right_tangents.w));
    swap_inverted_tangents(left_tangents, "OpenVR: Swapping top and bottom tan for left eye");
    swap_inverted_tangents(right_tangents, "OpenVR: Swapping top and bottom tan for right eye");
    eye_tangents[0] = absolute_tangents(left_tangents);
    eye_tangents[1] = absolute_tangents(right_tangents);
    compositor->SetTrackingSpace(vr::TrackingUniverseSeated);
    head_to_eye[0] = std::bit_cast<Matrix4x3rm<float>>(system->GetEyeToHeadTransform(vr::Eye_Left));
    auto const left_eye_to_head = head_to_eye[0];
    left_eye_to_head.invert_affine_into(head_to_eye[0]);
    head_to_eye[1] = std::bit_cast<Matrix4x3rm<float>>(system->GetEyeToHeadTransform(vr::Eye_Right));
    auto const right_eye_to_head = head_to_eye[1];
    right_eye_to_head.invert_affine_into(head_to_eye[1]);
    create_loading_overlay();
    render_models = vr::VRRenderModels();
    return system != nullptr;
}

bool VirtualRealityDeviceOpenVR::requires_context_locking() {
    auto* const available_compositor = compositor;
    if (available_compositor != nullptr) {
        graphics_api = VirtualRealityGraphicsApi::opengl;
    }
    return available_compositor != nullptr;
}

void VirtualRealityDeviceOpenVR::release_context() {
    stop_thread();
    loading_texture.reset();
    if (compositor != nullptr) {
        compositor->ClearLastSubmittedFrame();
        compositor->ClearSkyboxOverride();
    }
    VirtualRealityDevice::release_context();
}

void VirtualRealityDeviceOpenVR::after_present() {
    if (active && asynchronous != AsynchronousMode::synchronous) {
        return;
    }
    if (compositor != nullptr) {
        compositor->PostPresentHandoff();
    }
}

void VirtualRealityDeviceOpenVR::recenter() {
    if (chaperone != nullptr) {
        chaperone->ResetZeroPose(vr::TrackingUniverseSeated);
    }
}

void VirtualRealityDeviceOpenVR::post_create() {
    if (graphics_api == VirtualRealityGraphicsApi::opengl) {
        asynchronous = AsynchronousMode::direct;
        auto flags = loading_texture_flags;
        gui::Size const size = {.width = gui_width, .height = gui_height};
        loading_texture = create_render_texture(&size, PixelFormat::rgba8, &flags, 0);
    } else {
        asynchronous = AsynchronousMode::queued;
        start_thread();
        loading_texture = create_constant_color_texture(0xff000000u, true);
    }
    if (loading_texture != nullptr && compositor != nullptr) {
        std::array<vr::Texture_t, SKYBOX_FACE_COUNT> skybox;
        for (auto& face : skybox) {
            face = loading_texture_description();
        }
        auto const skybox_error = compositor->SetSkyboxOverride(skybox.data(), SKYBOX_FACE_COUNT);
        if (skybox_error != vr::VRCompositorError_None) {
            log_at_level(LogLevel::error)("OpenVR: compositor error=%d (%s)\n", static_cast<std::int32_t>(skybox_error), "SetSkyboxOverride");
        }
    }
    if (settings == nullptr) {
        log_at_level(LogLevel::notice)("OpenVR: Settings is nullptr\n");
        return;
    }
    vr::EVRSettingsError settings_error = vr::VRSettingsError_None;
    settings->SetBool("steamvr", "doNotFadeToGrid", true, &settings_error);
    if (settings_error == vr::VRSettingsError_None) {
        return;
    }
    log_at_level(LogLevel::notice)("Cannot set %s.%s\n", "steamvr", "doNotFadeToGrid");
    auto const reported_error = settings_error;
    log_at_level(LogLevel::notice)("Err: %d (%s)\n", static_cast<std::int32_t>(reported_error), settings->GetSettingsErrorNameFromEnum(reported_error));
}

bool VirtualRealityDeviceOpenVR::is_tracking() const {
    return system != nullptr;
}

bool VirtualRealityDeviceOpenVR::present() const {
    return false;
}

void VirtualRealityDeviceOpenVR::set_performance_hud(bool) {
}

void VirtualRealityDeviceOpenVR::vibrate(float left_frequency, float left_amplitude, float left_duration, float right_frequency, float right_amplitude,
                                         float right_duration) {
    if (input == nullptr) {
        return;
    }
    auto const left = left_frequency > 0.0f && 0.0f < left_amplitude && 0.0f < left_duration;
    auto const right = right_frequency > 0.0f && 0.0f < right_amplitude && 0.0f < right_duration;
    if (!left && !right) {
        return;
    }
    haptic_lock.lock();
    if (left && hands[0].haptic != vr::k_ulInvalidActionHandle) {
        input->TriggerHapticVibrationAction(hands[0].haptic, 0.0f, left_duration, left_frequency, left_amplitude, vr::k_ulInvalidInputValueHandle);
    }
    if (right && hands[1].haptic != vr::k_ulInvalidActionHandle) {
        input->TriggerHapticVibrationAction(hands[1].haptic, 0.0f, right_duration, right_frequency, right_amplitude, vr::k_ulInvalidInputValueHandle);
    }
    haptic_lock.unlock();
}

std::int32_t VirtualRealityDeviceOpenVR::poll_event() {
    if (system == nullptr) {
        return 0;
    }
    user_present.exchange(system->GetTrackedDeviceActivityLevel(vr::k_unTrackedDeviceIndex_Hmd) == vr::k_EDeviceActivityLevel_UserInteraction);
    vr::VREvent_t event;
    auto result = VirtualRealityEvent::none;
    auto polled = system->PollNextEvent(&event, sizeof(event));
    while (polled) {
        auto keeps_polling = true;
        result = VirtualRealityEvent::none;
        if (event.eventType == vr::VREvent_AudioSettingsHaveChanged) {
            result = VirtualRealityEvent::audio_settings_changed;
            keeps_polling = false;
        } else if (event.eventType == vr::VREvent_Quit) {
            system->AcknowledgeQuit_Exiting();
            result = VirtualRealityEvent::quit_requested;
            keeps_polling = false;
        }
        polled = system->PollNextEvent(&event, sizeof(event));
        if (!keeps_polling) {
            break;
        }
    }
    return static_cast<std::int32_t>(result);
}

bool VirtualRealityDeviceOpenVR::begin_frame() {
    auto* const frame_compositor = compositor;
    if (frame_compositor == nullptr) {
        return false;
    }
    frame_compositor->WaitGetPoses(poses.data(), vr::k_unMaxTrackedDeviceCount, nullptr, 0);
    frame_flags = {};
    vr::VRActiveActionSet_t active_set = {};
    active_set.ulActionSet = action_set;
    input->UpdateActionState(&active_set, sizeof(active_set), 1);
    auto& left_pose = tracked_poses[0].pose;
    auto& right_pose = tracked_poses[1].pose;
    vr::InputDigitalActionData_t digital;
    auto const trigger_value = [&](vr::VRActionHandle_t action) {
        input->GetDigitalActionData(action, &digital, sizeof(digital), vr::k_ulInvalidInputValueHandle);
        auto value = digital.bState ? 1.0f : 0.0f;
        if (!digital.bActive) {
            value = 0.0f;
        }
        return value;
    };
    left_pose.trigger = trigger_value(triggers[0]);
    right_pose.trigger = trigger_value(triggers[1]);
    auto const add_button = [&](vr::VRActionHandle_t action, VirtualRealityFrameFlag flag) {
        input->GetDigitalActionData(action, &digital, sizeof(digital), vr::k_ulInvalidInputValueHandle);
        if (digital.bActive && digital.bState) {
            frame_flags |= flag;
        }
    };
    add_button(open_menu, VirtualRealityFrameFlag::open_menu);
    add_button(recenter_view, VirtualRealityFrameFlag::recenter);
    add_button(next_seat, VirtualRealityFrameFlag::next_seat);
    add_button(next_train, VirtualRealityFrameFlag::next_train);
    add_button(next_car, VirtualRealityFrameFlag::next_car);
    add_button(enter_exit_ride, VirtualRealityFrameFlag::enter_exit_ride);
    add_button(change_view_mode, VirtualRealityFrameFlag::change_view_mode);
    vr::InputAnalogActionData_t analog;
    auto const stick_value = [&](vr::VRActionHandle_t action) {
        auto const analog_error = input->GetAnalogActionData(action, &analog, sizeof(analog), vr::k_ulInvalidInputValueHandle);
        if (analog_error != vr::VRInputError_None || !analog.bActive) {
            return Vector2<float>{};
        }
        return Vector2<float>{.x = analog.x, .y = analog.y};
    };
    left_pose.stick = stick_value(sticks[0]);
    right_pose.stick = stick_value(sticks[1]);
    apply_stick_dead_zone(left_pose.stick);
    apply_stick_dead_zone(right_pose.stick);
    vr::InputPoseActionData_t pose_data;
    vr::VRSkeletalSummaryData_t summary;
    auto const update_hand = [&](VirtualRealityHandActions const& hand, HeadMountedPose& controller, VirtualRealityFrameFlag pose_flag,
                                 VirtualRealityFrameFlag skeleton_flag, float offset_x) {
        auto const pose_error =
            input->GetPoseActionDataForNextFrame(hand.pose, vr::TrackingUniverseSeated, &pose_data, sizeof(pose_data), vr::k_ulInvalidInputValueHandle);
        if (pose_error == vr::VRInputError_None && pose_data.bActive && pose_data.pose.bPoseIsValid && pose_data.pose.bDeviceIsConnected) {
            frame_flags |= pose_flag;
            controller.matrix = std::bit_cast<Matrix4x3rm<float>>(pose_data.pose.mDeviceToAbsoluteTracking);
            controller.matrix.rotate_locally_around_x(-0.5235988f);
            controller.matrix.translate_locally(offset_x, -0.01f, 0.04f);
        }
        if (hand.skeleton == vr::k_ulInvalidActionHandle) {
            return;
        }
        if (input->GetSkeletalSummaryData(hand.skeleton, vr::VRSummaryType_FromAnimation, &summary) != vr::VRInputError_None) {
            return;
        }
        frame_flags |= skeleton_flag;
        std::copy(std::begin(summary.flFingerCurl), std::end(summary.flFingerCurl), controller.finger_curls.begin());
    };
    update_hand(hands[0], left_pose, VirtualRealityFrameFlag::left_pose, VirtualRealityFrameFlag::left_skeleton, 0.02f);
    update_hand(hands[1], right_pose, VirtualRealityFrameFlag::right_pose, VirtualRealityFrameFlag::right_skeleton, -0.02f);
    Matrix4x3rm<float> head;
    if (poses[vr::k_unTrackedDeviceIndex_Hmd].bPoseIsValid) {
        head = std::bit_cast<Matrix4x3rm<float>>(poses[vr::k_unTrackedDeviceIndex_Hmd].mDeviceToAbsoluteTracking);
        head.invert_rigid();
    } else {
        head = Matrix4x3rm<float>::identity();
    }
    eye_frames[0] = head_to_eye[0] * head;
    eye_frames[1] = head_to_eye[1] * head;
    return true;
}

void VirtualRealityDeviceOpenVR::end_frame() {
}

void VirtualRealityDeviceOpenVR::loading_screen(LoadingScreenState state, bool has_texture, std::uint64_t const* texture_name) {
    if (compositor == nullptr) {
        return;
    }
    RendererContextAcquisition acquisition(Renderer::instance());
    auto* const context = acquisition.lock.context;
    context->make_current();
    compositor->WaitGetPoses(poses.data(), vr::k_unMaxTrackedDeviceCount, nullptr, 0);
    context->unused_slot_twenty_three();
    context->unused_slot_twenty_four();
    if (state == LoadingScreenState::entered) {
        compositor->ClearLastSubmittedFrame();
    } else if (state == LoadingScreenState::left && overlay != nullptr && overlay_handle != vr::k_ulOverlayHandleInvalid) {
        overlay->ClearOverlayTexture(overlay_handle);
        overlay_texture_size = {};
        auto const hide_error = overlay->HideOverlay(overlay_handle);
        if (hide_error != vr::VROverlayError_None) {
            log_overlay_error(hide_error, "");
        }
    }
    if (has_texture) {
        set_overlay_texture(texture_name);
    }
    if (loading_texture != nullptr) {
        vr::Texture_t texture = {.handle = nullptr, .eType = vr::TextureType_DirectX, .eColorSpace = vr::ColorSpace_Gamma};
        void* handle = nullptr;
        if (graphics_api == VirtualRealityGraphicsApi::direct3d11) {
            handle = loading_texture.get()->native_texture_handle();
            texture.eType = vr::TextureType_DirectX;
        } else if (graphics_api == VirtualRealityGraphicsApi::opengl) {
            handle = texture_handle(loading_texture->texture_name());
            texture.eType = vr::TextureType_OpenGL;
        }
        if (handle != nullptr) {
            texture.handle = handle;
            compositor->Submit(vr::Eye_Left, &texture, nullptr, vr::Submit_Default);
            compositor->Submit(vr::Eye_Right, &texture, nullptr, vr::Submit_Default);
            compositor->PostPresentHandoff();
        }
    }
    context->done_current();
}

void VirtualRealityDeviceOpenVR::activated() {
    if (asynchronous == AsynchronousMode::direct) {
        compositor->ClearLastSubmittedFrame();
    }
}

void VirtualRealityDeviceOpenVR::deactivated() {
    if (asynchronous != AsynchronousMode::direct) {
        return;
    }
    if (overlay == nullptr || overlay_handle == vr::k_ulOverlayHandleInvalid) {
        return;
    }
    auto const hide_error = overlay->HideOverlay(overlay_handle);
    if (hide_error != vr::VROverlayError_None) {
        log_overlay_error(hide_error, "");
    }
    overlay->ClearOverlayTexture(overlay_handle);
    overlay_texture_size = {};
    overlay_visible = false;
}

void VirtualRealityDeviceOpenVR::submit_eye(RendererContext*, std::uint64_t const* texture_name, HeadMountedDisplayEye eye, std::int32_t flags) {
    if (eye == HeadMountedDisplayEye::none) {
        return;
    }
    if (compositor == nullptr) {
        return;
    }
    vr::Texture_t texture = {.handle = nullptr,
                             .eType = vr::TextureType_DirectX,
                             .eColorSpace = static_cast<vr::EColorSpace>(2 - static_cast<std::uint8_t>(flags))};
    if (graphics_api == VirtualRealityGraphicsApi::opengl) {
        texture.handle = texture_handle(*texture_name);
        texture.eType = vr::TextureType_OpenGL;
    } else if (graphics_api == VirtualRealityGraphicsApi::direct3d11) {
        texture.handle = texture_handle(*texture_name);
    }
    auto const submit_flags = static_cast<vr::EVRSubmitFlags>(static_cast<std::uint32_t>(active) << 5u);
    compositor->Submit(eye == HeadMountedDisplayEye::right ? vr::Eye_Right : vr::Eye_Left, &texture, nullptr, submit_flags);
}

void VirtualRealityDeviceOpenVR::submit_asynchronous_eye(RendererContext*, std::uint64_t const* texture_name, std::int32_t) {
    set_overlay_texture(texture_name);
}

void VirtualRealityDeviceOpenVR::create_loading_overlay() {
    if (overlay == nullptr) {
        return;
    }
    auto const open_composite = open_composite_runtime;
    if (overlay_handle != vr::k_ulOverlayHandleInvalid) {
        auto const destroy_error = overlay->DestroyOverlay(overlay_handle);
        if (destroy_error != vr::VROverlayError_None) {
            log_overlay_error(destroy_error, "");
        }
        overlay_handle = vr::k_ulOverlayHandleInvalid;
        if (overlay == nullptr) {
            return;
        }
    }
    auto const create_error = overlay->CreateOverlay("loadingscreen", "Loading Screen Overlay", &overlay_handle);
    if (create_error != vr::VROverlayError_None) {
        log_overlay_error(create_error, "");
        return;
    }
    log_at_level(LogLevel::verbose)("OpenVR: Overlay created\n");
    if (!open_composite) {
        auto const saved_option = engine_option(EngineOption::open_vr_runtime_initialization);
        set_engine_option(EngineOption::open_vr_runtime_initialization, true);
        auto const curvature_error = overlay->SetOverlayCurvature(overlay_handle, 0.22222221f);
        set_engine_option(EngineOption::open_vr_runtime_initialization, saved_option);
        if (curvature_error != vr::VROverlayError_None) {
            log_overlay_error(curvature_error, "");
        }
    }
    auto const width_error = overlay->SetOverlayWidthInMeters(overlay_handle, 3.0717795f);
    if (width_error != vr::VROverlayError_None) {
        log_overlay_error(width_error, "");
        return;
    }
    log_at_level(LogLevel::verbose)("OpenVR: Overlay set 2\n");
    vr::HmdMatrix34_t transform = {.m = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, -2.2f}}};
    auto const transform_error = overlay->SetOverlayTransformAbsolute(overlay_handle, vr::TrackingUniverseSeated, &transform);
    if (transform_error != vr::VROverlayError_None) {
        log_overlay_error(transform_error, "");
    }
}

std::string VirtualRealityDeviceOpenVR::string_property(vr::TrackedDeviceIndex_t device, vr::ETrackedDeviceProperty property,
                                                        vr::ETrackedPropertyError* error) const {
    std::string value;
    auto const length = system->GetStringTrackedDeviceProperty(device, property, nullptr, 0, error);
    if (length == 0) {
        value.clear();
        return value;
    }
    std::unique_ptr<char[]> const buffer(new char[length]);
    system->GetStringTrackedDeviceProperty(device, property, buffer.get(), length, error);
    buffer[length - 1] = 0;
    value.assign(buffer.get());
    return value;
}

void VirtualRealityDeviceOpenVR::set_overlay_texture(std::uint64_t const* texture_name) {
    if (overlay == nullptr || overlay_handle == vr::k_ulOverlayHandleInvalid) {
        return;
    }
    if (overlay_texture_size.width != gui_width || overlay_texture_size.height != gui_height) {
        if (overlay_texture_size.width != 0 || overlay_texture_size.height != 0) {
            overlay->ClearOverlayTexture(overlay_handle);
        }
        overlay_texture_size = {.width = gui_width, .height = gui_height};
    }
    if (graphics_api == VirtualRealityGraphicsApi::opengl || graphics_api == VirtualRealityGraphicsApi::direct3d11) {
        vr::Texture_t const texture = {
            .handle = texture_handle(*texture_name),
            .eType = graphics_api == VirtualRealityGraphicsApi::opengl ? vr::TextureType_OpenGL : vr::TextureType_DirectX,
            .eColorSpace = vr::ColorSpace_Gamma,
        };
        auto const texture_error = overlay->SetOverlayTexture(overlay_handle, &texture);
        if (texture_error != vr::VROverlayError_None) {
            log_overlay_error(texture_error, "SetOverlayTexture");
        }
    }
    if (overlay_visible) {
        return;
    }
    overlay_visible = true;
    auto const show_error = overlay->ShowOverlay(overlay_handle);
    if (show_error != vr::VROverlayError_None) {
        log_overlay_error(show_error, "ShowOverlay");
    }
}

void VirtualRealityDeviceOpenVR::log_overlay_error(vr::EVROverlayError error, char const* context) const {
    if (overlay != nullptr) {
        log_at_level(LogLevel::error)("OpenVR: overlay error=%s (%s)\n", overlay->GetOverlayErrorNameFromEnum(error), context);
        return;
    }
    log_at_level(LogLevel::error)("OpenVR: overlay error=%d (%s)\n", static_cast<std::int32_t>(error), context);
}

vr::Texture_t VirtualRealityDeviceOpenVR::loading_texture_description() const {
    if (graphics_api == VirtualRealityGraphicsApi::direct3d11) {
        return {.handle = loading_texture.get()->native_texture_handle(), .eType = vr::TextureType_DirectX, .eColorSpace = vr::ColorSpace_Gamma};
    }
    if (graphics_api == VirtualRealityGraphicsApi::opengl) {
        return {.handle = texture_handle(loading_texture->texture_name()), .eType = vr::TextureType_OpenGL, .eColorSpace = vr::ColorSpace_Gamma};
    }
    return {.handle = nullptr, .eType = vr::TextureType_Invalid, .eColorSpace = vr::ColorSpace_Gamma};
}
}
