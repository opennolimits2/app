#include "engine/dynamic_clouds_object.hpp"
#include "engine/renderer.hpp"
#include "engine/fatal_exception.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/engine.hpp"
#include "engine/engine_option.hpp"
#include "engine/program_environment.hpp"
#include "engine/entity_message_get_entity_tex.hpp"
#include "engine/game_object_message.hpp"
#include "engine/light.hpp"
#include "engine/noise.hpp"
#include "engine/partial_texture.hpp"
#include "engine/render_moving_object.hpp"
#include "engine/sound_layer_impl.hpp"
#include "engine/system.hpp"
#include "engine/texture.hpp"
#include "engine/texture_creation.hpp"
#include "engine/thread.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <new>
#include <utility>

namespace engine {

std::int32_t DynamicCloudsObject::sign(std::int32_t value) {
    if (value < 0) {
        return -1;
    }
    return value != 0 ? 1 : 0;
}

template <std::size_t grid_size>
float DynamicCloudsObject::interpolated_noise(CloudNoiseGrid<grid_size> const& grid, std::uint32_t lower_row, std::uint32_t upper_row, float row_fraction, float row_remaining,
                         float column_position) {
    constexpr auto MASK = static_cast<std::uint32_t>(grid_size - 1);
    auto const scaled = column_position * 8.0f;
    auto const column_fraction = scaled - std::floor(scaled);
    auto const column_cell = static_cast<std::int32_t>(std::floor(scaled));
    auto const left = static_cast<std::uint32_t>(column_cell) & MASK;
    auto const right = static_cast<std::uint32_t>(column_cell + 1) & MASK;
    auto const column_remaining = 1.0f - column_fraction;
    auto const lower = grid[lower_row][left] * column_remaining + column_fraction * grid[lower_row][right];
    auto const upper = grid[upper_row][left] * column_remaining + column_fraction * grid[upper_row][right];
    return lower * row_remaining + row_fraction * upper;
}

void DynamicCloudsObject::update_horizon_attenuation() {
    auto const raised_altitude = std::fmax(pending_altitude + -3.0f, 0.0f);
    auto const radius = static_cast<double>(raised_altitude) + 6371000.0;
    auto const extinction = pending_fog_density;
    auto const ratio = 6371000.0 / radius;
    auto const squared_sum = radius * radius + 40589641000000.0;
    auto const cross = radius * -12742000.0;
    auto const density = static_cast<double>(extinction);
    horizon_attenuation[0] = 0;
    for (std::int32_t index = 0; index < 127; ++index) {
        auto const height = unit_clamped(static_cast<double>(index + 1) / 127.0);
        auto const elevation = std::asin(height) + 1.5707963267948966;
        auto const remaining = 3.141592653589793 - elevation;
        auto const incidence = std::asin(ratio * std::sin(elevation));
        auto const distance = std::sqrt(cross * std::cos(remaining - incidence) + squared_sum);
        auto const transmittance = unit_clamped(std::exp(distance * density * -(distance * density)));
        auto const attenuation = static_cast<float>(std::pow(transmittance, static_cast<double>(0.3f)));
        std::uint8_t attenuation_byte = 0xff;
        if (!(attenuation > 0.0f)) {
            attenuation_byte = 0;
        } else if (attenuation < 1.0f) {
            attenuation_byte = static_cast<std::uint8_t>(round_to_integer(attenuation * 255.0f));
        }
        horizon_attenuation[static_cast<std::size_t>(index) + 1] = attenuation_byte;
    }
    horizon_changed = true;
}

void DynamicCloudsObject::apply_settings(DynamicCloudsSettings const* settings, bool immediately) {
    auto const new_coverage = unit_clamped(settings->coverage);
    auto const new_overcast = unit_clamped(settings->overcast);
    if (new_coverage != coverage || new_overcast != overcast) {
        pending_coverage = new_coverage;
        pending_overcast = new_overcast;
        height_scale = new_coverage * -0.4f + 1.0f;
        if (immediately) {
            restart_requested = true;
        }
    }
    auto const new_persistence = unit_clamped(settings->persistence);
    if (new_persistence != persistence) {
        pending_persistence = new_persistence;
        if (immediately) {
            restart_requested = true;
        }
    }
    auto const new_sharpness = unit_clamped(settings->sharpness);
    if (new_sharpness != sharpness) {
        pending_sharpness = new_sharpness;
        if (immediately) {
            restart_requested = true;
        }
    }
    set_fog(settings->fog_density, settings->altitude, settings->fog_enabled, immediately);
}

void DynamicCloudsObject::set_coverage(float new_coverage, float new_overcast, bool immediately) {
    auto const clamped_coverage = unit_clamped(new_coverage);
    auto const clamped_overcast = unit_clamped(new_overcast);
    if (clamped_coverage == coverage && clamped_overcast == overcast) {
        return;
    }
    pending_coverage = clamped_coverage;
    pending_overcast = clamped_overcast;
    height_scale = clamped_coverage * -0.4f + 1.0f;
    if (immediately) {
        restart_requested = true;
    }
}

void DynamicCloudsObject::set_persistence(float new_persistence, bool immediately) {
    auto const clamped = unit_clamped(new_persistence);
    if (clamped == persistence) {
        return;
    }
    pending_persistence = clamped;
    if (immediately) {
        restart_requested = true;
    }
}

void DynamicCloudsObject::set_sharpness(float new_sharpness, bool immediately) {
    auto const clamped = unit_clamped(new_sharpness);
    if (clamped == sharpness) {
        return;
    }
    pending_sharpness = clamped;
    if (immediately) {
        restart_requested = true;
    }
}

void DynamicCloudsObject::set_fog(float new_fog_density, float new_altitude, bool new_fog_enabled, bool immediately) {
    if (fog_enabled == new_fog_enabled && fog_density == new_fog_density && altitude == new_altitude) {
        return;
    }
    fog_enabled = new_fog_enabled;
    pending_fog_density = new_fog_density;
    pending_altitude = new_altitude;
    if (immediately) {
        update_horizon_attenuation();
        return;
    }
    horizon_update_requested = true;
}

void DynamicCloudsObject::set_color(Vector3<float> const& new_color) {
    color.x = new_color.x;
    color.y = new_color.y * 1.08f;
    color.z = new_color.z * 1.16f;
}

void DynamicCloudsObject::tick_in_parallel(TickEntityData const* data) {
    if (data->paused) {
        return;
    }
    pending_time_step = data->step_time + pending_time_step;
}

void DynamicCloudsObject::prepare_computation() {
    progress_steps.fetch_add(1);
    time = time + std::min(time_step * time_scale, 10.0f);
    octave_count = 1;
    density_offset = job_coverage + -0.5f;
    shadow_step_count = 0;
    for (std::int32_t index = 0; index < 512; ++index) {
        auto const fraction = static_cast<float>(index) / 511.0f;
        density_curve[static_cast<std::size_t>(index)] = 1.0f - std::pow(1.0f - job_sharpness, (fraction + fraction) * 255.0f);
    }
    auto shadows_reach = false;
    if (job_sun_valid) {
        auto const sun_x = job_sun_direction.x;
        auto const sun_z = job_sun_direction.z;
        auto const length = std::sqrt(sun_x * sun_x + sun_z * sun_z + 0.0f);
        auto step_x = 0.0f;
        auto step_z = 0.0f;
        if (!(length < 0x1p-22f)) {
            auto const inverse = 1.0f / length;
            step_x = sun_x * inverse * 64.0f;
            step_z = sun_z * inverse * 64.0f;
        }
        auto const target_x = round_to_integer(step_x);
        auto const target_z = round_to_integer(step_z);
        auto const distance_z = static_cast<std::uint32_t>(target_z < 0 ? -target_z : target_z);
        auto const distance_x = static_cast<std::uint32_t>(target_x < 0 ? -target_x : target_x);
        auto const minor = distance_z < distance_x ? distance_z : distance_x;
        auto const major = distance_z > distance_x ? distance_z : distance_x;
        auto count = 0u;
        if (major != 0) {
            auto const z_major = distance_z > distance_x;
            auto const sign_x = sign(target_x);
            auto const sign_z = sign(target_z);
            auto const minor_step = z_major ? CloudShadowOffset{.x = sign_x, .z = 0} : CloudShadowOffset{.x = 0, .z = sign_z};
            auto const major_step = z_major ? CloudShadowOffset{.x = 0, .z = sign_z} : CloudShadowOffset{.x = sign_x, .z = 0};
            auto const doubled_minor = static_cast<std::int32_t>(minor << 1);
            auto const doubled_major = static_cast<std::int32_t>(major << 1);
            auto error = doubled_minor - static_cast<std::int32_t>(major);
            count = std::min(major - 1, 64u);
            auto position = CloudShadowOffset{};
            for (std::uint32_t index = 0;;) {
                while (error >= 0) {
                    position.x += minor_step.x;
                    position.z += minor_step.z;
                    error -= doubled_major;
                }
                if (index == 64) {
                    break;
                }
                position.x += major_step.x;
                position.z += major_step.z;
                error += doubled_minor;
                shadow_offsets[index] = position;
                ++index;
                if (index == major) {
                    count += 1;
                    break;
                }
            }
        }
        shadow_step_count = std::min(static_cast<std::int32_t>(count), size);
        shadows_reach = shadow_step_count >= 1;
    }
    light_bias = 1.1f;
    shadow_base = job_coverage * 0.4f;
    if (shadows_reach) {
        for (std::int32_t index = 0; index < shadow_step_count; ++index) {
            auto const& offset = shadow_offsets[static_cast<std::size_t>(index)];
            auto const root = std::sqrt(static_cast<float>(offset.x * offset.x + offset.z * offset.z));
            shadow_distances[static_cast<std::size_t>(index)] = (root + root) * 0.01875f;
        }
        shadow_step_scale = 0.6f / static_cast<float>(shadow_step_count);
    } else {
        shadow_step_scale = 0.0f;
    }
    auto const base_frequency = 4.0f / static_cast<float>(size);
    for (auto doubled = base_frequency; octave_count < 32 && !(doubled > 0.5f); doubled += doubled) {
        ++octave_count;
    }
    coarse_noise_octave = -1;
    fine_noise_octave = -1;
    wide_noise_octave = -1;
    half_noise_octave = -1;
    octave_amplitudes[0] = 1.0f;
    auto const wide_base_frequency = static_cast<double>(base_frequency);
    for (std::int32_t octave = 0;;) {
        auto const scale = std::ldexp(1.0, octave);
        auto const frequency = static_cast<float>(scale * wide_base_frequency);
        auto const index = static_cast<std::size_t>(octave);
        octave_frequencies[index] = frequency;
        auto const cells = round_to_integer(scale * 4.0);
        octave_periods[index] = {.x = cells, .y = cells, .z = 0x100};
        if (wide_noise_octave < 0 && cells >= 64 && frequency == 1.0f) {
            wide_noise_octave = octave;
        } else if (half_noise_octave < 0 && cells >= 32 && frequency == 0.5f) {
            half_noise_octave = octave;
        } else if (coarse_noise_octave < 0 && cells == 4) {
            coarse_noise_octave = octave;
        } else if (fine_noise_octave < 0 && cells == 8) {
            fine_noise_octave = octave;
        }
        ++octave;
        if (octave >= octave_count) {
            break;
        }
        auto const amplitude = static_cast<float>(std::pow(static_cast<double>(job_persistence), static_cast<double>(octave)));
        octave_amplitudes[static_cast<std::size_t>(octave)] = amplitude;
        if (amplitude < 0.001953125f) {
            octave_count = octave;
            break;
        }
    }
    if (wide_noise_octave >= 0) {
        auto const depth = time * octave_frequencies[static_cast<std::size_t>(wide_noise_octave)];
        for (std::size_t row = 0; row < 64; ++row) {
            for (std::size_t column = 0; column < 64; ++column) {
                wide_noise[row][column] =
                    tileable_perlin_noise_3d(depth, static_cast<float>(static_cast<std::int32_t>(row)), static_cast<float>(static_cast<std::int32_t>(column)),
                                             0x100, 0x40, 0x40);
            }
        }
    }
    if (half_noise_octave >= 0) {
        auto const depth = time * octave_frequencies[static_cast<std::size_t>(half_noise_octave)];
        for (std::size_t row = 0; row < 64; ++row) {
            auto const row_position = static_cast<float>(static_cast<double>(static_cast<std::int32_t>(row)) * 0.5);
            for (std::size_t column = 0; column < 64; ++column) {
                auto const column_position = static_cast<float>(static_cast<double>(static_cast<std::int32_t>(column)) * 0.5);
                half_noise[row][column] = tileable_perlin_noise_3d(depth, row_position, column_position, 0x100, 0x20, 0x20);
            }
        }
    }
    if (coarse_noise_octave >= 0) {
        auto const index = static_cast<std::size_t>(coarse_noise_octave);
        auto const depth = time * octave_frequencies[index];
        for (std::size_t row = 0; row < 32; ++row) {
            auto const row_position = static_cast<float>(static_cast<std::int32_t>(row)) * 0.125f;
            for (std::size_t column = 0; column < 32; ++column) {
                auto const column_position = static_cast<float>(static_cast<std::int32_t>(column)) * 0.125f;
                coarse_noise[row][column] = tileable_perlin_noise_3d(depth, row_position, column_position, 0x100, 4, 4) * octave_amplitudes[index];
            }
        }
    }
    if (fine_noise_octave >= 0) {
        auto const index = static_cast<std::size_t>(fine_noise_octave);
        auto const depth = time * octave_frequencies[index];
        for (std::size_t row = 0; row < 64; ++row) {
            auto const row_position = static_cast<float>(static_cast<std::int32_t>(row)) * 0.125f;
            for (std::size_t column = 0; column < 64; ++column) {
                auto const column_position = static_cast<float>(static_cast<std::int32_t>(column)) * 0.125f;
                fine_noise[row][column] = tileable_perlin_noise_3d(depth, row_position, column_position, 0x100, 8, 8) * octave_amplitudes[index];
            }
        }
    }
}

void DynamicCloudsObject::compute_density_lines() {
    progress_steps.fetch_add(1);
    auto const first_line = next_line;
    auto const line_count = size;
    auto const last_line = std::min(first_line + density_lines_per_step, line_count);
    if (last_line <= first_line) {
        return;
    }
    auto const octaves = octave_count;
    if (octaves >= 1) {
        auto const last_octave = octaves - 1;
        auto const current_time = time;
        std::array<float, 1024> accumulated;
        for (auto line = first_line; line != last_line; ++line) {
            auto const line_position = static_cast<float>(line);
            auto* const samples = density_samples.data() + static_cast<std::ptrdiff_t>(line) * static_cast<std::ptrdiff_t>(static_cast<std::uint32_t>(line_count));
            for (std::int32_t octave = 0; octave != octaves; ++octave) {
                auto const index = static_cast<std::size_t>(octave);
                auto const amplitude = octave_amplitudes[index];
                auto const frequency = octave_frequencies[index];
                auto const row_position = frequency * line_position;
                TileablePerlinNoisePlane plane;
                plane.prepare(current_time * frequency, row_position, octave_periods[index].z, octave_periods[index].y);
                auto const grid_row = static_cast<std::uint32_t>(static_cast<std::int32_t>(row_position)) & 0x3f;
                auto const finish = [&](std::int32_t column, float value) {
                    auto const sample_index = static_cast<std::size_t>(column);
                    if (octave == last_octave) {
                        auto const sum = octave != 0 ? value + accumulated[sample_index] : value;
                        auto const density = std::max(static_cast<float>(static_cast<double>(sum) * 0.5 + static_cast<double>(density_offset)), 0.0f);
                        samples[column].density = density;
                        auto curve_index = static_cast<std::int32_t>(density * 256.0f);
                        curve_index = curve_index < 0x1ff ? curve_index : 0x1ff;
                        curve_index = curve_index > 0 ? curve_index : 0;
                        samples[column].shaped = density_curve[static_cast<std::uint32_t>(curve_index)];
                        return;
                    }
                    accumulated[sample_index] = octave != 0 ? value + accumulated[sample_index] : value;
                };
                auto const wide_value = [&](std::int32_t column) {
                    auto const grid_column = static_cast<std::uint32_t>(static_cast<std::int32_t>(frequency * static_cast<float>(column))) & 0x3f;
                    return amplitude * wide_noise[grid_column][grid_row];
                };
                if (octave == wide_noise_octave) {
                    for (std::int32_t column = 0; column < line_count; ++column) {
                        finish(column, wide_value(column));
                    }
                    continue;
                }
                auto const scaled_row = row_position * 8.0f;
                auto const row_fraction = scaled_row - std::floor(scaled_row);
                auto const row_cell = static_cast<std::int32_t>(std::floor(scaled_row));
                auto const row_remaining = 1.0f - row_fraction;
                auto const fine_lower = static_cast<std::uint32_t>(row_cell) & 0x3f;
                auto const fine_upper = static_cast<std::uint32_t>(row_cell + 1) & 0x3f;
                auto const coarse_lower = static_cast<std::uint32_t>(row_cell) & 0x1f;
                auto const coarse_upper = static_cast<std::uint32_t>(row_cell + 1) & 0x1f;
                for (std::int32_t column = 0; column < line_count; ++column) {
                    auto const column_position = frequency * static_cast<float>(column);
                    if (octave == half_noise_octave) {
                        auto const grid_column = static_cast<std::uint32_t>(static_cast<std::int32_t>(column_position)) & 0x3f;
                        finish(column, amplitude * half_noise[grid_column][grid_row]);
                    } else if (octave == coarse_noise_octave) {
                        finish(column, interpolated_noise(coarse_noise, coarse_lower, coarse_upper, row_fraction, row_remaining, column_position));
                    } else if (octave == fine_noise_octave) {
                        finish(column, interpolated_noise(fine_noise, fine_lower, fine_upper, row_fraction, row_remaining, column_position));
                    } else {
                        finish(column, amplitude * plane.noise(column_position, octave_periods[index].x));
                    }
                }
            }
        }
    }
    next_line = last_line;
}

void DynamicCloudsObject::compute_lighting_lines() {
    progress_steps.fetch_add(1);
    auto const first_column = next_line;
    auto const line_count = size;
    auto const last_column = std::min(first_column + lighting_lines_per_step, line_count);
    if (last_column <= first_column) {
        return;
    }
    if (line_count >= 1) {
        auto const step_count = shadow_step_count;
        auto const bias = light_bias;
        auto const negative_step_scale = -shadow_step_scale;
        auto const negative_base = -shadow_base;
        auto const divisor = static_cast<std::uint32_t>(line_count);
        std::array<std::int32_t, 64> row_offsets;
        for (std::int32_t row = 0; row != line_count; ++row) {
            for (std::int32_t step = 0; step < step_count; ++step) {
                auto wrapped = row + shadow_offsets[static_cast<std::size_t>(step)].z;
                while (wrapped >= line_count) {
                    wrapped -= line_count;
                }
                auto const deficit = static_cast<std::uint32_t>(std::max(wrapped, 0) - wrapped);
                auto const wraps = deficit != 0 ? (deficit - 1) / divisor + 1 : 0u;
                wrapped += line_count * static_cast<std::int32_t>(wraps);
                row_offsets[static_cast<std::size_t>(step)] = wrapped * line_count;
            }
            auto const row_base = static_cast<std::int64_t>(row) * static_cast<std::int64_t>(divisor);
            for (auto column = first_column; column != last_column; ++column) {
                auto const index = static_cast<std::int64_t>(column) + row_base;
                auto const shaped = density_samples[index].shaped;
                auto blocked = 0;
                if (shaped != 0.0f && step_count >= 1) {
                    for (std::int32_t step = 0; step < step_count; ++step) {
                        auto const step_index = static_cast<std::size_t>(step);
                        auto const shifted = column + shadow_offsets[step_index].x;
                        auto const deficit = static_cast<std::uint32_t>(std::max(shifted, 0) - shifted);
                        auto const wraps = deficit != 0 ? (deficit - 1) / divisor + 1 : 0u;
                        auto wrapped = shifted + line_count * static_cast<std::int32_t>(wraps);
                        while (wrapped >= line_count) {
                            wrapped -= line_count;
                        }
                        auto const neighbour = density_samples[row_offsets[step_index] + wrapped].shaped;
                        auto const height = shadow_distances[step_index] - shaped;
                        if (height <= neighbour) {
                            ++blocked;
                        }
                    }
                }
                auto const shadowed = negative_step_scale * static_cast<float>(blocked) + bias;
                auto const light = negative_base * density_samples[index].density + shadowed;
                std::uint8_t light_byte = 0;
                if (light <= 0.0f) {
                    light_byte = 0;
                } else if (light >= 1.0f) {
                    light_byte = 0xff;
                } else {
                    light_byte = static_cast<std::uint8_t>(std::lrint(light * 255.0f));
                }
                auto const opacity = shaped * 1.12f;
                std::int32_t opacity_value = 0;
                if (opacity <= 0.0f) {
                    opacity_value = 0;
                } else if (opacity >= 1.0f) {
                    opacity_value = 0xff;
                } else {
                    auto const value = static_cast<std::int32_t>(std::lrint(std::pow(opacity, 1.5f) * 255.0f));
                    opacity_value = value < 0xff ? value : 0xff;
                }
                auto const texel = static_cast<std::int32_t>(static_cast<std::uint32_t>(index) << 1);
                lighting_texels[texel] = light_byte;
                lighting_texels[texel + 1] = static_cast<std::uint8_t>(opacity_value);
            }
        }
    }
    next_line = last_column;
}
}

namespace engine {
namespace {
constexpr std::size_t FRONT_TEXTURE = 0;
constexpr std::size_t BACK_TEXTURE = 1;
constexpr std::size_t HORIZON_TEXTURE = 2;
constexpr std::int32_t HORIZON_TEXTURE_WIDTH = 0x80;
}

void DynamicCloudsObject::compute_all_lines() {
    prepare_computation();
    next_line = 0;
    if (size < 1) {
        return;
    }
    do {
        compute_density_lines();
    } while (next_line < size);
    next_line = 0;
    if (size < 1) {
        return;
    }
    do {
        compute_lighting_lines();
    } while (next_line < size);
}

void DynamicCloudsObject::compute_lines_paced() {
    prepare_computation();
    next_line = 0;
    if (size < 1) {
        return;
    }
    while (!job_hurried.load(std::memory_order_acquire)) {
        System::sleep(static_cast<std::uint32_t>(step_pause_milliseconds.load(std::memory_order_acquire)));
        compute_density_lines();
        if (next_line >= size) {
            break;
        }
    }
    next_line = 0;
    if (size < 1) {
        return;
    }
    while (!job_hurried.load(std::memory_order_acquire)) {
        System::sleep(static_cast<std::uint32_t>(step_pause_milliseconds.load(std::memory_order_acquire)));
        compute_lighting_lines();
        if (next_line >= size) {
            return;
        }
    }
}

void DynamicCloudsObject::run() {
    for (;;) {
        if (fatal_shutdown_started() != 0) {
            wait_for_sound_frame();
        }
        job_event.wait();
        auto const command = job_command.load(std::memory_order_acquire);
        if (command == CloudJobCommand::compute_now) {
            compute_all_lines();
        } else if (command == CloudJobCommand::compute_paced) {
            compute_lines_paced();
        } else if (command == CloudJobCommand::stop) {
            return;
        } else {
            continue;
        }
        job_finished.store(true, std::memory_order_release);
        job_done.post();
    }
}

void DynamicCloudsObject::prepare_job_inputs() {
    time_step = pending_time_step;
    pending_time_step = 0;
    previous_overcast = job_overcast;
    previous_coverage = job_coverage;
    job_coverage = pending_coverage;
    job_overcast = pending_overcast;
    job_sharpness = pending_sharpness;
    job_persistence = pending_persistence;
    job_sun_direction = {};
    job_sun_valid = false;
    for (auto const& light : registered_lights()) {
        if (!light->directional) {
            continue;
        }
        job_sun_direction = light->direction;
        job_sun_valid = true;
        return;
    }
}

void DynamicCloudsObject::commit_pending_settings() {
    coverage = pending_coverage;
    overcast = pending_overcast;
    persistence = pending_persistence;
    sharpness = pending_sharpness;
    fog_density = pending_fog_density;
    altitude = pending_altitude;
    progress_steps.store(0, std::memory_order_release);
}

void DynamicCloudsObject::present_textures(bool presented_front) {
    std::swap(textures[FRONT_TEXTURE], textures[BACK_TEXTURE]);
    front_texture_changed = back_texture_changed;
    back_texture_changed = presented_front;
    commit_pending_settings();
}

void DynamicCloudsObject::update(bool incremental) {
    if (horizon_update_requested) {
        horizon_update_requested = false;
        update_horizon_attenuation();
    }
    if (job_state == CloudJobState::presented) {
        present_textures(front_texture_changed);
        job_state = CloudJobState::idle;
    } else if (job_state == CloudJobState::collected) {
        progress_steps.fetch_add(1, std::memory_order_acq_rel);
        front_texture_changed = true;
        job_state = CloudJobState::presented;
    } else if (job_state == CloudJobState::running && job_finished.load(std::memory_order_acquire)) {
        job_done.wait();
        job_finished.store(false, std::memory_order_release);
        job_state = CloudJobState::collected;
    }
    if (incremental) {
        if (job_state == CloudJobState::idle) {
            job_state = CloudJobState::running;
            prepare_job_inputs();
            job_command.store(CloudJobCommand::compute_paced, std::memory_order_release);
            job_event.signal();
        }
    } else {
        if (job_state != CloudJobState::idle && job_state <= CloudJobState::presented) {
            auto presented_front = front_texture_changed;
            if (job_state == CloudJobState::running) {
                auto const pause = step_pause_milliseconds.exchange(0, std::memory_order_acq_rel);
                job_done.wait();
                job_finished.store(false, std::memory_order_release);
                step_pause_milliseconds.store(pause, std::memory_order_release);
                job_state = CloudJobState::collected;
            }
            if (job_state == CloudJobState::collected) {
                progress_steps.fetch_add(1, std::memory_order_acq_rel);
                job_state = CloudJobState::presented;
                presented_front = true;
            }
            present_textures(presented_front);
        }
        if (job_state != CloudJobState::idle) {
            job_state = CloudJobState::idle;
        }
    }
    if (job_state == CloudJobState::idle && restart_requested) {
        prepare_job_inputs();
        job_command.store(CloudJobCommand::compute_now, std::memory_order_release);
        job_event.signal();
        job_done.wait();
        job_finished.store(false, std::memory_order_release);
        front_texture_changed = true;
        back_texture_changed = true;
        commit_pending_settings();
        restart_requested = false;
    }
    auto const progress = static_cast<float>(progress_steps.load(std::memory_order_acquire)) * progress_scale;
    auto const remaining = 1.0f - progress;
    auto const blended_coverage = previous_coverage * remaining + progress * job_coverage;
    auto const blended_overcast = previous_overcast * remaining + progress * job_overcast;
    auto const brightness = blended_overcast * -0.2f + 1.0f;
    Vector4<float> const sky_tint = {.x = color.x * brightness, .y = color.y * brightness, .z = brightness * color.z, .w = unit_clamped(progress)};
    set_custom_parameter(0, sky_tint);
    auto const covered = blended_coverage * -0.7f + 1.0f;
    auto const shaded = blended_overcast * -0.26f + covered;
    auto const light = unit_clamped(shaded);
    auto const light_squared = light * light;
    auto const unlit = 1.0f - light_squared;
    auto const lit = light_squared * light_squared;
    auto const red_weight = 0.8f * light_squared;
    auto const green_weight = 0.9f * light_squared;
    Vector4<float> const shadow_tint = {.x = (red_weight * unlit + lit) * sky_tint.x,
                                        .y = (green_weight * unlit + lit) * sky_tint.y,
                                        .z = light_squared * sky_tint.z,
                                        .w = 0};
    set_custom_parameter(1, shadow_tint);
}

void DynamicCloudsObject::play_begin() {
    time = 0;
    pending_time_step = 0;
    restart_requested = true;
    update(false);
}

bool DynamicCloudsObject::handle_message(void* raw_message) {
    auto* const message = static_cast<EntityMessage*>(raw_message);
    if (message->type == GameObjectMessageType::shader_parameters) {
        auto* const parameters = shader_parameters.get();
        static_cast<EntityMessageGetEntityParams*>(message)->parameters = parameters;
        auto const& offset = wind_offset();
        auto& value = parameters->values.front();
        value.x = offset.x * scroll_speed;
        value.y = offset.y * scroll_speed;
        value.z = texture_coordinate_scale;
        value.w = height_scale;
        return true;
    }
    if (message->type != GameObjectMessageType::texture) {
        return GameObject::handle_message(message);
    }
    auto* const texture_message = static_cast<EntityMessageGetEntityTex*>(message);
    if (auto const index = texture_message->value; index <= HORIZON_TEXTURE) {
        texture_message->texture = std::static_pointer_cast<Texture const>(textures[index]);
    }
    return true;
}

void DynamicCloudsObject::upload_textures(RendererContext* context) {
    if (front_texture_changed) {
        front_texture_changed = false;
        if (auto* const texture = textures[FRONT_TEXTURE].get(); texture != nullptr) {
            texture->set_pixels(context, lighting_texels, size * 2, 0, -1);
            texture->advance_texture_name();
        }
    }
    if (back_texture_changed) {
        back_texture_changed = false;
        if (auto* const texture = textures[BACK_TEXTURE].get(); texture != nullptr) {
            texture->set_pixels(context, lighting_texels, size * 2, 0, -1);
            texture->advance_texture_name();
        }
    }
    if (!horizon_changed) {
        return;
    }
    horizon_changed = false;
    auto* const texture = textures[HORIZON_TEXTURE].get();
    texture->set_pixels(context, horizon_attenuation.data(), HORIZON_TEXTURE_WIDTH, 0, -1);
    texture->advance_texture_name();
}

std::unique_ptr<DynamicCloudsSettings> DynamicCloudsObject::current_settings() const {
    return std::make_unique<DynamicCloudsSettings>(DynamicCloudsSettings{
        .coverage = coverage,
        .overcast = overcast,
        .persistence = persistence,
        .sharpness = sharpness,
        .fog_density = fog_density,
        .altitude = altitude,
        .fog_enabled = fog_enabled,
    });
}

namespace {
constexpr ShaderFlag base_object_shader_flags{};
constexpr auto base_object_flags = GameObjectFlag::parent_message;
constexpr std::int32_t MAXIMUM_SIZE = 0x400;
constexpr TextureFlag lighting_texture_flags = clamped_texture_flags;
constexpr std::int32_t FAST_PROCESSOR_COUNT = 3;
constexpr std::int32_t DUAL_PROCESSOR_COUNT = 2;
constexpr float INITIAL_UNSET_VALUE = -1.0f;
constexpr std::uint32_t LIGHTING_TEXEL_ALIGNMENT = 0x10;

}

std::int32_t DynamicCloudsObject::divide_like_hardware(std::int32_t dividend, std::int32_t divisor) {
    return divisor == 0 ? 0 : dividend / divisor;
}

std::int32_t DynamicCloudsObject::chunk_count(std::int32_t dividend, std::int32_t divisor) {
    auto const remainder = dividend - divide_like_hardware(dividend, divisor) * divisor;
    return divide_like_hardware(dividend, divisor) + (remainder != 0 ? 1 : 0);
}

DynamicCloudsObject::DynamicCloudsObject(JobState& job, Model* model, std::uint32_t flags, float new_scroll_speed, float new_texture_coordinate_scale)
    : RenderMovingObject(job, &base_object_shader_flags, &base_object_flags, model), scroll_speed(new_scroll_speed),
      texture_coordinate_scale(new_texture_coordinate_scale) {
    try {
        set_render_layers(flags);
        size = MAXIMUM_SIZE;
        std::int32_t renderer_size = 0;
        Renderer::instance()->get_integer(RendererInteger::maximum_texture_size, &renderer_size);
        if (size > renderer_size) {
            size = renderer_size;
        }
        color = {};
        renderer_option_flag = Renderer::instance()->get_boolean(RendererBoolean::bgra_upload_preferred);
        EntityParameters::resize_shader_parameter_block(shader_parameters, 1);
        shader_parameters->values.front() = {.x = 0.0f, .y = 0.0f, .z = 1.0f, .w = 1.0f};
        auto const texture_format = core_profile_context() ? PixelFormat::rg8 : PixelFormat::luminance8_alpha8;
        BitmapSize const lighting_size = {.width = size, .height = size};
        TextureFlag front_flags = {};
        textures[FRONT_TEXTURE] = create_blank_texture(&lighting_size, texture_format, &front_flags);
        TextureFlag back_flags = {};
        textures[BACK_TEXTURE] = create_blank_texture(&lighting_size, texture_format, &back_flags);
        BitmapSize const horizon_size = {.width = HORIZON_TEXTURE_WIDTH, .height = 1};
        auto horizon_flags = lighting_texture_flags;
        textures[HORIZON_TEXTURE] = create_blank_texture(&horizon_size, luma_format(), &horizon_flags);
        time = 0;
        auto const texel_count = static_cast<std::uint32_t>(size * size);
        lighting_texels = static_cast<std::uint8_t*>(allocate_aligned_elements(LIGHTING_TEXEL_ALIGNMENT, 1, texel_count << 1));
        density_samples.assign(texel_count, CloudDensitySample{});
        coverage = INITIAL_UNSET_VALUE;
        pending_coverage = 0.4f;
        height_scale = pending_coverage * -0.4f + 1.0f;
        overcast = INITIAL_UNSET_VALUE;
        pending_overcast = 0;
        persistence = INITIAL_UNSET_VALUE;
        pending_persistence = 0.51f;
        sharpness = INITIAL_UNSET_VALUE;
        pending_sharpness = 0.07f;
        fog_density = INITIAL_UNSET_VALUE;
        pending_fog_density = 0;
        altitude = 0;
        pending_altitude = 0;
        fog_enabled = false;
        time_scale = 0.6f;
        pending_time_step = 0;
        auto const processors = static_cast<std::int32_t>(System::processor_information(ProcessorInformation::logical_processor_count));
        if (processors >= FAST_PROCESSOR_COUNT) {
            step_pause_milliseconds.store(3, std::memory_order_release);
            density_lines_per_step = std::min(size, 3);
            lighting_lines_per_step = std::min(size, 5);
        } else if (processors == DUAL_PROCESSOR_COUNT) {
            step_pause_milliseconds.store(4, std::memory_order_release);
            density_lines_per_step = std::min(size, 2);
            lighting_lines_per_step = std::min(size, 4);
        } else {
            step_pause_milliseconds.store(5, std::memory_order_release);
            density_lines_per_step = 1;
            lighting_lines_per_step = 1;
        }
        auto const total_steps = chunk_count(size, density_lines_per_step) + chunk_count(size, lighting_lines_per_step) + 2;
        progress_scale = 1.0f / static_cast<float>(total_steps);
        progress_steps.store(0, std::memory_order_release);
        update_horizon_attenuation();
        restart_requested = false;
        previous_overcast = 0;
        previous_coverage = 0;
        time_step = 0;
        job_coverage = 0;
        job_overcast = 0;
        job_sharpness = 0;
        job_persistence = 0;
        job_sun_direction = {};
        job_sun_valid = false;
        register_tick_entity(this, true);
        job_command.store(CloudJobCommand::none, std::memory_order_release);
        job_finished.store(false, std::memory_order_release);
        job_state = CloudJobState::idle;
        std::function<void()> const body = std::bind(&DynamicCloudsObject::run, this);
        thread = std::make_unique<Thread>(body);
        thread->set_priority(engine_thread_count > 2 ? ThreadPriority::low : ThreadPriority::lowest);
        thread->start();
        prepare_job_inputs();
        job_command.store(CloudJobCommand::compute_now, std::memory_order_release);
        job_event.signal();
        job_done.wait();
        job_finished.store(false, std::memory_order_release);
        front_texture_changed = true;
        back_texture_changed = true;
        commit_pending_settings();
    } catch (...) {
        shader_parameters.reset();
        thread.reset();
        textures[HORIZON_TEXTURE].reset();
        textures[BACK_TEXTURE].reset();
        textures[FRONT_TEXTURE].reset();
        throw;
    }
}

DynamicCloudsObject::~DynamicCloudsObject() {
    if (job_state == CloudJobState::running) {
        step_pause_milliseconds.store(0, std::memory_order_release);
        job_done.wait();
        job_finished.store(false, std::memory_order_release);
    }
    job_hurried.store(true, std::memory_order_release);
    job_command.store(CloudJobCommand::stop, std::memory_order_release);
    job_event.signal();
    if (thread != nullptr) {
        thread->join();
        thread.reset();
    }
    unregister_tick_entity(this);
    free_aligned_elements(lighting_texels);
    lighting_texels = nullptr;
    shader_parameters.reset();
    textures[HORIZON_TEXTURE].reset();
    textures[BACK_TEXTURE].reset();
    textures[FRONT_TEXTURE].reset();
}
}
