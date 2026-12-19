#include "engine/engine_option.hpp"

#include "engine/allege.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/log_function.hpp"
#include "engine/perspective_shadow_map_manager.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/shadow_reset.hpp"

#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <memory>

namespace engine {

namespace {

bool vertex_shader_logging_option = false;
bool shadow_depth_without_compare_option = false;
bool pixel_shader_logging_option = false;
bool crash_report_suppressed = false;
bool open_vr_runtime_initialization_option = false;
bool oculus_runtime_initialization_option = false;
std::uint8_t timedemo_option = 0;
std::uint8_t high_quality_shadows_option = 0;

void store_power_of_two(std::int32_t& target, std::int32_t value) {
    ASSERT(value > 0 && std::has_single_bit(static_cast<std::uint32_t>(value)));
    target = value;
}

}

void switch_water_cutout(bool active) {
    auto const index = water_cutout_switch->index;
    auto const currently_active = water_cutout_switch->active;
    if (active) {
        if (currently_active) {
            return;
        }
        submit_render_queue();
        wait_render_queue();
        auto& bits = render_state_switch_bits();
        if (bits.bit_count <= index) {
            bits.resize(index + 1);
        }
        bits.words[index >> 6] |= std::uint64_t{1} << (index & 63);
        water_cutout_switch->active = true;
        return;
    }
    if (!currently_active) {
        return;
    }
    submit_render_queue();
    wait_render_queue();
    auto& bits = render_state_switch_bits();
    if (bits.bit_count <= index) {
        bits.resize(index + 1);
    }
    bits.words[index >> 6] &= ~(std::uint64_t{1} << (index & 63));
    water_cutout_switch->active = false;
}

void set_engine_option(EngineOption option, bool value) {
    switch (option) {
    case EngineOption::verbose_log:
        verbose_log_option = value;
        return;
    case EngineOption::water_rendering:
        RenderOptions::instance().water_rendering = value;
        return;
    case EngineOption::water_reflection:
        RenderOptions::instance().water_reflection = value;
        return;
    case EngineOption::timedemo:
        timedemo_option = value;
        return;
    case EngineOption::water_cutout:
        switch_water_cutout(value);
        return;
    case EngineOption::shadow_depth_without_compare:
        shadow_depth_without_compare_option = value;
        return;
    case EngineOption::shadows_available:
        shadows_available_option = value;
        return;
    case EngineOption::spot_light_shadows:
        spot_light_shadows_option = value;
        return;
    case EngineOption::high_quality_shadows:
        high_quality_shadows_option = value;
        return;
    case EngineOption::z_feather:
        if (z_feather_option == value) {
            return;
        }
        z_feather_option = value;
        return;
    case EngineOption::bloom:
        RenderOptions::instance().bloom = value;
        return;
    case EngineOption::sun_shafts:
        RenderOptions::instance().sun_shafts = value;
        return;
    case EngineOption::ambient_occlusion:
        RenderOptions::instance().ambient_occlusion = value;
        return;
    case EngineOption::fatal_error_message_box:
        fatal_error_message_box_suppressed = !value;
        return;
    case EngineOption::vertex_shader_logging:
        vertex_shader_logging_option = value;
        return;
    case EngineOption::pixel_shader_logging:
        pixel_shader_logging_option = value;
        return;
    case EngineOption::separate_emission:
        RenderOptions::instance().separate_emission = value;
        return;
    case EngineOption::no_direct_write:
        RenderOptions::instance().no_direct_write = value;
        return;
    case EngineOption::oculus_runtime_initialization:
        oculus_runtime_initialization_option = value;
        return;
    case EngineOption::open_vr_runtime_initialization:
        open_vr_runtime_initialization_option = value;
        return;
    case EngineOption::crash_report:
        crash_report_suppressed = !value;
        return;
    default:
        return;
    }
}

bool engine_option(EngineOption option) {
    switch (option) {
    case EngineOption::verbose_log:
        return verbose_log_option;
    case EngineOption::water_rendering:
        return RenderOptions::instance().water_rendering;
    case EngineOption::water_reflection:
        return RenderOptions::instance().water_reflection;
    case EngineOption::timedemo:
        return timedemo_option != 0;
    case EngineOption::water_cutout:
        return water_cutout_switch->active;
    case EngineOption::shadow_depth_without_compare:
        return shadow_depth_without_compare_option;
    case EngineOption::shadows_available:
        return shadows_available_option;
    case EngineOption::spot_light_shadows:
        return spot_light_shadows_option;
    case EngineOption::high_quality_shadows:
        return high_quality_shadows_option != 0;
    case EngineOption::z_feather:
        return z_feather_option;
    case EngineOption::bloom:
        return RenderOptions::instance().bloom;
    case EngineOption::sun_shafts:
        return RenderOptions::instance().sun_shafts;
    case EngineOption::ambient_occlusion:
        return RenderOptions::instance().ambient_occlusion;
    case EngineOption::fatal_error_message_box:
        return !fatal_error_message_box_suppressed;
    case EngineOption::vertex_shader_logging:
        return vertex_shader_logging_option;
    case EngineOption::pixel_shader_logging:
        return pixel_shader_logging_option;
    case EngineOption::separate_emission:
        return RenderOptions::instance().separate_emission;
    case EngineOption::no_direct_write:
        return RenderOptions::instance().no_direct_write;
    case EngineOption::oculus_runtime_initialization:
        return oculus_runtime_initialization_option;
    case EngineOption::open_vr_runtime_initialization:
        return open_vr_runtime_initialization_option;
    case EngineOption::crash_report:
        return !crash_report_suppressed;
    default:
        return false;
    }
}

void set_engine_test_parameter(std::int32_t index, double value) {
    if (static_cast<std::uint32_t>(index) > 7) {
        return;
    }
    std::atomic_ref<double>(engine_test_parameters()[static_cast<std::uint32_t>(index)]).store(value, std::memory_order_release);
}

double engine_test_parameter(std::int32_t index) {
    if (static_cast<std::uint32_t>(index) > 7) {
        return 0.0;
    }
    return std::atomic_ref<double>(engine_test_parameters()[static_cast<std::uint32_t>(index)]).load(std::memory_order_acquire);
}

void set_engine_value(std::int32_t option, std::int32_t value) {
    switch (option) {
    case 3: {
        auto const limited = value < 2 ? value : 2;
        texture_compression_mode() = static_cast<TextureCompressionMode>(limited > 0 ? limited : 0);
        return;
    }
    case 4:
        store_power_of_two(texture_size_divisor_value(), value);
        return;
    case 5:
        store_power_of_two(texture_minimum_size_value(), value);
        return;
    case 6: {
        std::int32_t maximum = 0;
        Renderer::instance()->get_integer(RendererInteger::maximum_anisotropy, &maximum);
        auto const limit = maximum > 1 ? maximum : 1;
        auto const limited = value < limit ? value : limit;
        texture_anisotropy_value() = value > 0 ? limited : 0;
        return;
    }
    case 7: {
        auto const limited = value < 4 ? value : 4;
        auto const quality = limited > 0 ? limited : 0;
        if (shadow_quality_value() == quality) {
            return;
        }
        shadow_quality_value() = static_cast<std::uint8_t>(quality);
        recreate_shadows();
        return;
    }
    default:
        return;
    }
}

namespace {

constexpr std::int32_t SHADOW_SPLIT_COUNT = 3;
constexpr std::uint32_t HIGHEST_SHADOW_QUALITY_INDEX = 3;
constexpr std::array<std::int32_t, 4> SHADOW_RESOLUTIONS = {512, 1024, 2048, 2048};

}

void recreate_shadows() {
    auto& manager = PerspectiveShadowMapManager::instance_owner();
    if (manager != nullptr) {
        log_verbose("Destroying Shadows\n");
        manager.reset();
    }
    auto const quality_index = static_cast<std::uint32_t>(shadow_quality_value()) - 1;
    if (quality_index <= HIGHEST_SHADOW_QUALITY_INDEX) {
        auto const resolution = SHADOW_RESOLUTIONS[quality_index];
        auto const& bounds = world_bounds();
        manager = std::make_unique<PerspectiveShadowMapManager>(bounds.minimum.x, bounds.maximum.x, bounds.minimum.y, bounds.maximum.y, bounds.minimum.z,
                                                                bounds.maximum.z);
        log_verbose("Creating Shadows (%dx%dx%d)\n", SHADOW_SPLIT_COUNT, resolution, resolution);
        if (!manager->configure(shadow_depth_without_compare_option, resolution, SHADOW_SPLIT_COUNT, static_cast<std::int32_t>(shadow_gpu_count()))) {
            log_verbose("Destroying Shadows\n");
            manager.reset();
        }
    }
    if (manager != nullptr) {
        return;
    }
    shadows_available_option = false;
}

std::int32_t engine_value(std::int32_t option) {
    switch (option) {
    case 0:
        return static_cast<std::int32_t>(water_cutout_switch->index);
    case 1:
    case 2:
        return 12;
    case 3:
        return static_cast<std::int32_t>(texture_compression_mode());
    case 4:
        return texture_size_divisor_value();
    case 5:
        return texture_minimum_size_value();
    case 6:
        return texture_anisotropy_value();
    case 7:
        return shadow_quality_value();
    default:
        return 0;
    }
}

void set_sun_shadows(bool available, Vector3<float> const* direction) {
    auto* manager = PerspectiveShadowMapManager::instance();
    if (manager == nullptr) {
        return;
    }
    auto const delta_x = direction->x - manager->last_light_direction.x;
    auto const delta_y = direction->y - manager->last_light_direction.y;
    auto const delta_z = direction->z - manager->last_light_direction.z;
    auto const distance = delta_x * delta_x + delta_y * delta_y + delta_z * delta_z;
    if (distance > 1.0e-8f) {
        manager->light_direction = *direction;
        manager->last_light_direction = *direction;
    }
    shadows_available_option = available;
}

TextureCompressionMode& texture_compression_mode() {
    static TextureCompressionMode value = TextureCompressionMode::enabled_by_default;
    return value;
}

std::uint8_t& shadow_quality_value() {
    static std::uint8_t value = 0;
    return value;
}

std::int32_t& texture_size_divisor_value() {
    static std::int32_t value = 0;
    return value;
}

std::int32_t& texture_minimum_size_value() {
    static std::int32_t value = 0;
    return value;
}

std::int32_t& texture_anisotropy_value() {
    static std::int32_t value = 0;
    return value;
}

}
