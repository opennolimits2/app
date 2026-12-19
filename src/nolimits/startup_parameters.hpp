#pragma once

#include "engine/file_path.hpp"
#include "engine/renderer_backend.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
enum class VirtualRealityMode {
    automatic,
    forced,
    disabled,
};

enum class MultiGpuOption {
    none,
    multi_gpu,
    no_detection,
};

struct StartupParameters {
    bool timedemo = false;
    bool opengl_profile_full = false;
    bool opengl_profile_check_error = false;
    bool opengl_check_texture_error = false;
    bool developer = false;
    MultiGpuOption multi_gpu = MultiGpuOption::none;
    bool stereo_3d = false;
    bool opengl_debug_output = false;
    bool telemetry = false;
    bool oculus_vr = false;
    bool open_vr = false;
    bool open_xr = false;
    bool show_startup_paths = false;
    std::uint16_t telemetry_port = 15151;
    bool open_park = false;
    bool open_file_from_finder = false;
    bool open_paused = false;
    bool no_direct_write = false;
    bool no_native_console = false;
    VirtualRealityMode vr_mode = VirtualRealityMode::automatic;
    engine::RendererBackend renderer_type = engine::RendererBackend::automatic;
    std::string open_park_path;
    engine::FilePath base_directory;
    std::vector<engine::FilePath> data_directories;
    engine::FilePath help_directory;
    std::vector<std::string> unknown_parameters;
    std::vector<std::string> command_line;

    void parse(std::vector<std::string> const& arguments);
    std::vector<std::string> restart_arguments(bool keep_renderer_choice) const;
};

StartupParameters& startup_parameters();
}
