#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/matrix.hpp"
#include "engine/spin_lock.hpp"
#include "engine/virtual_reality_device.hpp"

#include <openvr.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace engine {
struct RendererContext;
struct Texture;

struct VirtualRealityHandActions {
    vr::VRActionHandle_t pose = vr::k_ulInvalidActionHandle;
    vr::VRActionHandle_t skeleton = vr::k_ulInvalidActionHandle;
    vr::VRActionHandle_t haptic = vr::k_ulInvalidActionHandle;
};

struct VirtualRealityDeviceOpenVR : VirtualRealityDevice {
    vr::IVRSystem* system = nullptr;
    vr::IVRCompositor* compositor = nullptr;
    vr::IVRRenderModels* render_models = nullptr;
    vr::IVRSettings* settings = nullptr;
    vr::IVRChaperone* chaperone = nullptr;
    vr::IVRInput* input = nullptr;
    vr::IVROverlay* overlay = nullptr;
    vr::VROverlayHandle_t overlay_handle = vr::k_ulOverlayHandleInvalid;
    gui::Size overlay_texture_size;
    std::array<vr::TrackedDevicePose_t, vr::k_unMaxTrackedDeviceCount> poses{};
    vr::VRActionSetHandle_t action_set = vr::k_ulInvalidActionSetHandle;
    std::array<VirtualRealityHandActions, 2> hands{};
    std::array<vr::VRActionHandle_t, 2> triggers{};
    std::array<vr::VRActionHandle_t, 2> sticks{};
    vr::VRActionHandle_t open_menu = vr::k_ulInvalidActionHandle;
    vr::VRActionHandle_t recenter_view = vr::k_ulInvalidActionHandle;
    vr::VRActionHandle_t next_seat = vr::k_ulInvalidActionHandle;
    vr::VRActionHandle_t next_car = vr::k_ulInvalidActionHandle;
    vr::VRActionHandle_t next_train = vr::k_ulInvalidActionHandle;
    vr::VRActionHandle_t enter_exit_ride = vr::k_ulInvalidActionHandle;
    vr::VRActionHandle_t change_view_mode = vr::k_ulInvalidActionHandle;
    std::shared_ptr<Texture> loading_texture;
    SpinLock haptic_lock;
    std::array<Matrix4x3rm<float>, 2> head_to_eye{};
    std::string action_manifest_path;
    bool vive_mv_model = false;
    bool open_composite_runtime = false;
    bool initialized = false;

    explicit VirtualRealityDeviceOpenVR(char const* manifest_path);
    ~VirtualRealityDeviceOpenVR() override;
    static std::unique_ptr<VirtualRealityDevice> create(FilePath const& manifest_path);
    char const* name() const override;
    VirtualRealityDeviceType device_type() const override;
    bool detect() override;
    bool open(std::string* error, bool timedemo) override;
    bool requires_context_locking() override;
    void release_context() override;
    void after_present() override;
    void recenter() override;
    void post_create() override;
    bool is_tracking() const override;
    bool present() const override;
    void set_performance_hud(bool visible) override;
    void vibrate(float left_frequency, float left_amplitude, float left_duration, float right_frequency, float right_amplitude, float right_duration) override;
    std::int32_t poll_event() override;
    bool begin_frame() override;
    void end_frame() override;
    void loading_screen(LoadingScreenState state, bool has_texture, std::uint64_t const* texture_name) override;
    void activated() override;
    void deactivated() override;
    void submit_eye(RendererContext* context, std::uint64_t const* texture_name, HeadMountedDisplayEye eye, std::int32_t flags) override;
    void submit_asynchronous_eye(RendererContext* context, std::uint64_t const* texture_name, std::int32_t flags) override;
    void create_loading_overlay();
    std::string string_property(vr::TrackedDeviceIndex_t device, vr::ETrackedDeviceProperty property, vr::ETrackedPropertyError* error) const;
    void set_overlay_texture(std::uint64_t const* texture_name);
    void log_overlay_error(vr::EVROverlayError error, char const* context) const;
    vr::Texture_t loading_texture_description() const;
};
}
