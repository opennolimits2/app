#include "nolimits/main_application.hpp"

#include "engine/engine_initialization.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/renderer.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/virtual_reality_device_open_vr.hpp"
#include "nolimits/application.hpp"
#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/park_package.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/rc_sound_layer.hpp"
#include "nolimits/registered_object.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/user_interface.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {
std::unique_ptr<PlayViews> current_play_views;
std::uint8_t renderer_capabilities_logged = 0;
constexpr std::uint8_t wind_sound_priority = 4;

template <typename Element>
void release_all_references(std::vector<Element>& references) {
    for (auto& reference : references) {
        reference.reset();
    }
    references.clear();
}

void start_wind_sound(engine::SoundLayer* layer, engine::JobState& job) {
    {
        engine::FilePath const path("base:data/sounds/coaster/wind.wav");
        auto loaded = layer->get_static_sound_from_file(job, path, engine::SoundLoadOption{});
        wind_sound_handle.reset(loaded.release_ownership());
    }
    auto* const handle = static_cast<engine::SoundPlayHandle*>(wind_sound_handle.get());
    if (handle == nullptr) {
        return;
    }
    engine::SoundLayer* lock = nullptr;
    layer->set_priority(lock, handle, wind_sound_priority);
    layer->set_gain(lock, handle, 0.0f);
    layer->set_relative(lock, handle, true);
    if (lock != nullptr) {
        lock->unlock();
    }
}

DetectedDeviceKind existing_device_kind() {
    if (!engine::engine_virtual_reality_device()->detect()) {
        return DetectedDeviceKind::none;
    }
    if (engine::engine_virtual_reality_device()->device_type() == engine::VirtualRealityDeviceType::oculus) {
        return DetectedDeviceKind::oculus;
    }
    if (engine::engine_virtual_reality_device()->device_type() == engine::VirtualRealityDeviceType::open_vr) {
        return DetectedDeviceKind::open_vr;
    }
    return engine::engine_virtual_reality_device()->device_type() == engine::VirtualRealityDeviceType::open_xr ? DetectedDeviceKind::open_xr : DetectedDeviceKind::other;
}

void discard_device() {
    engine::engine_virtual_reality_device().reset();
}
}

DetectedDeviceKind detect_virtual_reality_device(DeviceSelectionOption const* options) {
    if (engine::engine_virtual_reality_device() != nullptr) {
        return existing_device_kind();
    }
    auto const flags = *options;
    auto const automatic = (flags & (DeviceSelectionOption::automatic | DeviceSelectionOption::oculus_disabled)) == DeviceSelectionOption::automatic;
    auto const open_vr_requested = has_flag(flags, DeviceSelectionOption::open_vr) && !has_flag(flags, DeviceSelectionOption::open_vr_disabled);
    auto const open_xr_requested = has_flag(flags, DeviceSelectionOption::open_xr) && !has_flag(flags, DeviceSelectionOption::open_xr_disabled);
    auto detected = DetectedDeviceKind::none;
    if (!has_flag(flags, DeviceSelectionOption::oculus_disabled) && (automatic || !(open_vr_requested || open_xr_requested))) {
        engine::engine_virtual_reality_device() = create_oculus_device();
        if (auto* device = engine::engine_virtual_reality_device().get(); device != nullptr) {
            if (device->detect()) {
                detected = DetectedDeviceKind::oculus;
            } else {
                discard_device();
            }
        }
    }
    if (engine::engine_virtual_reality_device() == nullptr && !has_flag(flags, DeviceSelectionOption::open_vr_disabled) &&
        (open_vr_requested || !(automatic || open_xr_requested))) {
        engine::engine_virtual_reality_device() = create_open_vr_device();
        if (auto* device = engine::engine_virtual_reality_device().get(); device != nullptr) {
            if (device->detect()) {
                detected = DetectedDeviceKind::open_vr;
            } else {
                discard_device();
            }
        }
    }
    if (automatic || has_flag(flags, DeviceSelectionOption::open_xr_disabled) || engine::engine_virtual_reality_device() != nullptr || !open_xr_requested ||
        open_vr_requested) {
        return detected;
    }
    auto const& parameters = engine::EngineInitParameters::instance();
    engine::engine_virtual_reality_device() = create_open_xr_device(parameters.application_name.c_str(), parameters.version, parameters.version);
    auto* device = engine::engine_virtual_reality_device().get();
    if (device == nullptr) {
        return detected;
    }
    if (device->detect()) {
        return DetectedDeviceKind::open_xr;
    }
    discard_device();
    return detected;
}

void create_virtual_reality_device(DeviceSelectionOption const* options, std::string* error) {
    if (engine::engine_virtual_reality_device() == nullptr) {
        auto detection_options = *options;
        detect_virtual_reality_device(&detection_options);
    }
    auto* device = engine::engine_virtual_reality_device().get();
    if (engine::head_mounted_display() != nullptr || device == nullptr) {
        error->assign("No device detected");
        return;
    }
    if (device->open(error, has_flag(*options, DeviceSelectionOption::timedemo))) {
        engine::head_mounted_display() = device;
    }
}

void deinitialize_virtual_reality_device() {
    if (engine::engine_virtual_reality_device() != nullptr) {
        engine::leveled_log()(engine::LogLevel::detail, "%s", "deinitVRDevice\n");
        discard_device();
    }
    engine::head_mounted_display() = nullptr;
}

std::unique_ptr<engine::VirtualRealityDevice> create_oculus_device() {
    return nullptr;
}

std::unique_ptr<engine::VirtualRealityDevice> create_open_vr_device() {
    auto path = engine::application_directory();
    path.append_component("openvr");
    path.append_component("nolimits2_actions.json");
    return engine::VirtualRealityDeviceOpenVR::create(path);
}

std::unique_ptr<engine::VirtualRealityDevice> create_open_xr_device(char const*, std::uint32_t, std::uint64_t) {
    return nullptr;
}

PlayViews* play_views_instance() {
    return current_play_views.get();
}

Direct3DRendererCapabilities* as_direct3d_renderer(engine::Renderer*) {
    return nullptr;
}

void initialize_park_session_globals() {
    engine::JobState job;
    scene_object_cache_instance = std::make_unique<SceneObjectCache>();
    rendered_park = nullptr;
    park_package.reset();
    ordered_object_registry().clear();
    unordered_object_registry().clear();
    auto* const layer = engine::SoundLayer::instance();
    RCSoundLayer::owner() = std::make_unique<RCSoundLayer>();
    RCSoundLayer::instance()->initialize(layer);
    auto vibration = std::make_unique<ControllerVibration>();
    vibration->reset();
    controller_vibration_instance = std::move(vibration);
    current_play_views = std::make_unique<PlayViews>();
    wind_sound_playing = false;
    if (layer != nullptr) {
        start_wind_sound(layer, job);
    }
    wheel_material_cache = std::make_unique<WheelMaterialCache>();
}

void release_park_session_globals() {
    if (wind_sound_handle != nullptr) {
        if (wind_sound_playing) {
            engine::SoundLayer* lock = nullptr;
            engine::SoundLayer::instance()->stop(lock, static_cast<engine::SoundPlayHandle*>(wind_sound_handle.get()));
            if (lock != nullptr) {
                lock->unlock();
            }
            wind_sound_playing = false;
        }
        wind_sound_handle.reset();
    }
    if (click_sound_handle != nullptr) {
        engine::SoundLayer* lock = nullptr;
        engine::SoundLayer::instance()->stop(lock, static_cast<engine::SoundPlayHandle*>(click_sound_handle.get()));
        if (lock != nullptr) {
            lock->unlock();
        }
        click_sound_handle.reset();
    }
    release_park();
    release_all_references(ordered_object_registry());
    release_all_references(unordered_object_registry());
    current_play_views.reset();
    controller_vibration_instance.reset();
    if (RCSoundLayer::instance() != nullptr) {
        RCSoundLayer::instance()->deinitialize();
        RCSoundLayer::owner().reset();
    }
    scene_object_cache_instance.reset();
    wheel_material_cache.reset();
}

float occlusion_buffer_scale() {
    return 0.125f;
}

void log_renderer_capabilities() {
    if ((renderer_capabilities_logged & 1) != 0) {
        return;
    }
    renderer_capabilities_logged = 1;
    auto* renderer = engine::Renderer::instance();
    std::int32_t value = 0;
    renderer->get_integer(engine::RendererInteger::maximum_color_attachments, &value);
    engine::log_at_level(engine::LogLevel::detail)("MaxColorBuffers: %d\n", value);
    renderer->get_integer(engine::RendererInteger::maximum_varying_vectors, &value);
    engine::log_at_level(engine::LogLevel::detail)("MaxVaryingVectors: %d\n", value);
    engine::log_at_level(engine::LogLevel::detail)("Depth intensity textures: %d\n",
                                                   static_cast<std::uint32_t>(renderer->get_boolean(engine::RendererBoolean::depth_textures)));
    engine::log_at_level(engine::LogLevel::detail)("Hardware shadow mapping: %d\n",
                                                   static_cast<std::uint32_t>(renderer->get_boolean(engine::RendererBoolean::hardware_shadow_mapping)));
    engine::log_at_level(engine::LogLevel::detail)("Hardware shadow mapping PCF: %d\n",
                                                   static_cast<std::uint32_t>(renderer->get_boolean(engine::RendererBoolean::hardware_shadow_mapping_pcf)));
    engine::log_at_level(engine::LogLevel::detail)("Non power of 2 textures: %d\n",
                                                   static_cast<std::uint32_t>(renderer->get_boolean(engine::RendererBoolean::non_power_of_two_textures)));
    auto const load_texture = static_cast<std::uint32_t>(renderer->get_boolean(engine::RendererBoolean::bgra_upload_preferred));
    auto const read_buffer = static_cast<std::uint32_t>(renderer->get_boolean(engine::RendererBoolean::bgra_read_preferred));
    engine::log_at_level(engine::LogLevel::detail)("BGRA is preferred: Load Texture: %d, Read Buffer: %d\n", load_texture, read_buffer);
    engine::log_at_level(engine::LogLevel::detail)("S3TC: %d\n", static_cast<std::uint32_t>(renderer->get_boolean(engine::RendererBoolean::s3tc_compression)));
    engine::log_at_level(engine::LogLevel::detail)("Automatic mipmaps: %d\n",
                                                   static_cast<std::uint32_t>(renderer->get_boolean(engine::RendererBoolean::automatic_mipmaps)));
    engine::log_at_level(engine::LogLevel::detail)("Texture LOD bias: %d\n",
                                                   static_cast<std::uint32_t>(renderer->get_boolean(engine::RendererBoolean::texture_lod_bias)));
    engine::log_at_level(engine::LogLevel::detail)("Polygon Offset: %d\n",
                                                   static_cast<std::uint32_t>(renderer->get_boolean(engine::RendererBoolean::polygon_offset)));
}

bool renderer_requirements_missing() {
    auto* renderer = engine::Renderer::instance();
    if (renderer != nullptr) {
        if (renderer->is_software_renderer()) {
            engine::log_at_level(engine::LogLevel::error)("FATAL ERROR: Software renderers are not supported.\n");
            return true;
        }
        std::int32_t opengl_version = 0;
        if (renderer->shader_platform(&opengl_version) == engine::ShaderPlatform::opengl) {
            if (opengl_version <= 0x302) {
                engine::log_at_level(engine::LogLevel::error)("FATAL ERROR: Incompatible graphics card. The graphics driver reported to be less than OpenGL 3.3. At least OpenGL "
                                      "3.3 is required.\n");
                return true;
            }
        } else if (auto const* direct3d = as_direct3d_renderer(renderer); direct3d != nullptr) {
            if (direct3d->vertex_shader_version < 3 || direct3d->pixel_shader_version < 3) {
                engine::log_at_level(engine::LogLevel::error)("FATAL ERROR: Graphics card or driver does not support ShaderModel 3.0\n");
                return true;
            }
            if (!direct3d->unsigned_byte_normalized) {
                engine::log_at_level(engine::LogLevel::error)("FATAL ERROR: Graphics card or driver does not support UByte4N data type\n");
                return true;
            }
        }
    }
    std::int32_t color_buffers = 0;
    std::int32_t varying_vectors = 0;
    renderer->get_integer(engine::RendererInteger::maximum_color_attachments, &color_buffers);
    renderer->get_integer(engine::RendererInteger::maximum_varying_vectors, &varying_vectors);
    if (color_buffers <= 3) {
        engine::log_at_level(engine::LogLevel::error)("FATAL ERROR: Incompatible graphics card. The graphics driver reported to have a max of %d MRTs. A minimum of 4 is "
                              "required.\n",
                              color_buffers);
        return true;
    }
    if (varying_vectors <= 9) {
        engine::log_at_level(engine::LogLevel::error)("FATAL ERROR: Incompatible graphics card. The graphics driver reported to have only %d varying vectors. A minimum of "
                              "10 is required.\n",
                              varying_vectors);
        return true;
    }
    return false;
}

void update_telemetry_server() {
    if (telemetry_server_set()) {
        return;
    }
    auto const* current = settings();
    if (current->telemetry_server_enable == telemetry_server_enabled() &&
        current->telemetry_server_port == telemetry_server_port()) {
        return;
    }
    if (telemetry_server_enabled()) {
        engine::log_at_level(engine::LogLevel::notice)("Stopping telemetry server.\n");
        if (telemetry_server_enabled()) {
            stop_telemetry_server();
            shutdown_telemetry();
            telemetry_server_enabled() = false;
        }
    }
    current = settings();
    if (!current->telemetry_server_enable) {
        return;
    }
    telemetry_server_enabled() = true;
    telemetry_server_port() = current->telemetry_server_port;
    initialize_telemetry();
    if (!start_telemetry_server(telemetry_server_port())) {
        return;
    }
    engine::log_at_level(engine::LogLevel::notice)("Telemetry server started on port: %u\n", static_cast<std::uint32_t>(telemetry_server_port()));
}

void log_fatal_message(char const* text) {
    engine::leveled_log()(engine::LogLevel::warning, "%s\n", text);
}
}
