#pragma once

#include "engine/entity_parameters.hpp"
#include "engine/event.hpp"
#include "engine/game_object.hpp"
#include "engine/game_object_message.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/lightweight_semaphore.hpp"
#include "engine/render_moving_object.hpp"
#include "engine/tick_entity_data.hpp"
#include "engine/vector.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct JobState;
struct Model;
struct RendererContext;
struct Texture;
struct Thread;

struct DynamicCloudsSettings {
    float coverage = 0;
    float overcast = 0;
    float persistence = 0;
    float sharpness = 0;
    float fog_density = 0;
    float altitude = 0;
    bool fog_enabled = false;
};

struct CloudOctavePeriod {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t z = 0;
};

struct CloudShadowOffset {
    std::int32_t x = 0;
    std::int32_t z = 0;
};

struct CloudDensitySample {
    float shaped = 0;
    float density = 0;
};

template <std::size_t size>
using CloudNoiseGrid = std::array<std::array<float, size>, size>;

enum class CloudJobCommand : std::uint8_t {
    none = 0,
    stop = 1,
    compute_now = 2,
    compute_paced = 3,
};

enum class CloudJobState : std::uint8_t {
    idle = 0,
    running = 1,
    collected = 2,
    presented = 3,
};

struct DynamicCloudsObject : RenderMovingObject {
    DynamicCloudsObject(JobState& job, Model* model, std::uint32_t flags, float new_scroll_speed, float new_texture_coordinate_scale);
    ~DynamicCloudsObject() override;
    bool handle_message(void* raw_message) override;
    void play_begin() override;
    void tick_in_parallel(TickEntityData const* data) override;

    std::int32_t octave_count = 0;
    std::array<float, 32> octave_amplitudes = {};
    std::array<float, 32> octave_frequencies = {};
    std::array<CloudOctavePeriod, 32> octave_periods = {};
    std::int32_t size = 0;
    std::int32_t density_lines_per_step = 0;
    std::int32_t lighting_lines_per_step = 0;
    float coverage = 0;
    float pending_coverage = 0;
    float overcast = 0;
    float pending_overcast = 0;
    float persistence = 0;
    float pending_persistence = 0;
    float sharpness = 0;
    float pending_sharpness = 0;
    float fog_density = 0;
    float pending_fog_density = 0;
    float altitude = 0;
    float pending_altitude = 0;
    Vector3<float> color;
    float scroll_speed = 0;
    float texture_coordinate_scale = 0;
    float height_scale = 1.0f;
    float time_scale = 0;
    float density_offset = 0;
    std::vector<CloudDensitySample> density_samples;
    std::uint8_t* lighting_texels = nullptr;
    std::int32_t shadow_step_count = 0;
    std::array<CloudShadowOffset, 64> shadow_offsets = {};
    std::array<float, 64> shadow_distances = {};
    std::array<float, 512> density_curve = {};
    float time = 0;
    float pending_time_step = 0;
    float time_step = 0;
    float job_coverage = 0;
    float job_overcast = 0;
    float job_sharpness = 0;
    float job_persistence = 0;
    Vector3<float> job_sun_direction;
    bool job_sun_valid = false;
    std::atomic<CloudJobCommand> job_command = CloudJobCommand::none;
    std::atomic<bool> job_finished = false;
    std::atomic<bool> job_hurried = false;
    std::atomic<std::int32_t> step_pause_milliseconds = 0;
    float shadow_step_scale = 0;
    float shadow_base = 0;
    float light_bias = 0;
    float previous_overcast = 0;
    float previous_coverage = 0;
    CloudNoiseGrid<64> wide_noise;
    std::int32_t wide_noise_octave = 0;
    CloudNoiseGrid<64> half_noise;
    std::int32_t half_noise_octave = 0;
    CloudNoiseGrid<32> coarse_noise;
    std::int32_t coarse_noise_octave = 0;
    CloudNoiseGrid<64> fine_noise;
    std::int32_t fine_noise_octave = 0;
    bool fog_enabled = false;
    bool renderer_option_flag = false;
    bool restart_requested = false;
    CloudJobState job_state = CloudJobState::idle;
    std::int32_t next_line = 0;
    float progress_scale = 0;
    std::atomic<std::int32_t> progress_steps = 0;
    std::array<std::uint8_t, 128> horizon_attenuation = {};
    std::array<std::shared_ptr<Texture>, 3> textures;
    std::unique_ptr<Thread> thread;
    Event job_event;
    LightweightSemaphore job_done;
    IntrusivePointer<EntityParameters> shader_parameters;
    bool horizon_update_requested = false;
    bool horizon_changed = false;
    bool front_texture_changed = false;
    bool back_texture_changed = false;

    void update_horizon_attenuation();
    void apply_settings(DynamicCloudsSettings const* settings, bool immediately);
    void set_coverage(float new_coverage, float new_overcast, bool immediately);
    void set_persistence(float new_persistence, bool immediately);
    void set_sharpness(float new_sharpness, bool immediately);
    void set_fog(float new_fog_density, float new_altitude, bool new_fog_enabled, bool immediately);
    void set_color(Vector3<float> const& new_color);
    void prepare_computation();
    void compute_density_lines();
    void compute_lighting_lines();
    void compute_all_lines();
    void compute_lines_paced();
    void run();
    void prepare_job_inputs();
    void commit_pending_settings();
    void present_textures(bool presented_front);
    void update(bool incremental);
    void upload_textures(RendererContext* context);
    std::unique_ptr<DynamicCloudsSettings> current_settings() const;

private:
    static std::int32_t sign(std::int32_t value);
    template <std::size_t grid_size>
    static float interpolated_noise(CloudNoiseGrid<grid_size> const& grid, std::uint32_t lower_row, std::uint32_t upper_row, float row_fraction,
                                    float row_remaining, float column_position);
    static std::int32_t divide_like_hardware(std::int32_t dividend, std::int32_t divisor);
    static std::int32_t chunk_count(std::int32_t dividend, std::int32_t divisor);
};


}
