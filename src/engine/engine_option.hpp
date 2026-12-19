#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/entity.hpp"
#include "engine/flags.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/render_options.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
enum class RenderStateSwitchFlag : std::uint32_t {
    light_groups = 0x1,
    water_cutout = 0x2,
};
}

template <>
inline constexpr bool is_flag_enum<engine::RenderStateSwitchFlag> = true;

namespace engine {
enum class TextureCompressionMode : std::uint8_t {
    enabled_by_default = 0,
    enabled = 1,
    disabled = 2,
};

struct EntityWithStateBit : Entity {
    explicit EntityWithStateBit(RenderStateSwitchFlag initial_state_flags);
    ~EntityWithStateBit() override;

    std::uint32_t index = 0xffffffff;
    RenderStateSwitchFlag state_flags{};

    std::int32_t register_render_state_switch();
};

struct GroundFogEntity : EntityWithStateBit {
    GroundFogEntity();

    Plane<float> plane = {};
    Vector4<float> water_light = {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f};
    bool active = false;
};

enum class EngineOption {
    verbose_log,
    water_rendering,
    water_reflection,
    timedemo,
    water_cutout,
    shadow_depth_without_compare,
    shadows_available,
    spot_light_shadows,
    high_quality_shadows,
    z_feather,
    bloom,
    sun_shafts,
    ambient_occlusion,
    fatal_error_message_box,
    vertex_shader_logging,
    pixel_shader_logging,
    separate_emission,
    no_direct_write,
    oculus_runtime_initialization,
    open_vr_runtime_initialization,
    crash_report,
};

void set_engine_option(EngineOption option, bool value);
bool engine_option(EngineOption option);
void set_engine_value(std::int32_t option, std::int32_t value);
std::int32_t engine_value(std::int32_t option);

std::array<double, 8>& engine_test_parameters();
void set_engine_test_parameter(std::int32_t index, double value);
double engine_test_parameter(std::int32_t index);

inline bool verbose_log_option = false;
TextureCompressionMode& texture_compression_mode();
inline bool shadows_available_option = false;
inline bool spot_light_shadows_option = false;
std::uint8_t& shadow_quality_value();
inline bool z_feather_option = false;
inline bool fatal_error_message_box_suppressed = false;
std::int32_t& texture_size_divisor_value();
std::int32_t& texture_minimum_size_value();
std::int32_t& texture_anisotropy_value();
inline IntrusivePointer<GroundFogEntity> water_cutout_switch;

void switch_water_cutout(bool active);
void recreate_shadows();
}
