#pragma once

#include "engine/background_job.hpp"
#include "engine/float_curve.hpp"
#include "engine/lightweight_semaphore.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/render_targets.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/shadow_matrices.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "engine/visible_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct LightEntity;

struct PerspectiveShadowMapManager {
    struct ComputeRunnable;
    struct ComputePassRunnable;

    Vector3<double> bounds_minimum;
    Vector3<double> bounds_maximum;
    Vector3<double> scene_minimum;
    Vector3<double> scene_maximum;
    std::int32_t split_count = 0;
    std::int32_t resolution = 0;
    std::array<ShadowSplit, 3> splits;
    std::array<ShadowPass, 6> passes;
    Vector2<float> focus_range = {.x = -500.0f, .y = 0.05f};
    float fade_out_distance = 36.0f;
    gui::Rect viewport;
    ViewState camera_view;
    Vector3<float> light_direction = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    Vector3<float> last_light_direction{};
    FloatCurve minimum_near_curve;
    std::array<FloatCurve, 3> split_far_curves;
    LightweightSemaphore splits_ready;
    std::array<LightweightSemaphore, 6> pass_ready;
    IntrusivePointer<ComputeRunnable> compute_job;
    std::array<IntrusivePointer<ComputePassRunnable>, 5> pass_jobs;
    std::vector<ShadowCacheEntry> cache_entries;
    IntrusivePointer<FrameBuffer> saved_render_target;
    std::int32_t spot_shadow_count = 0;
    std::int32_t gpu_count = 0;
    std::int32_t gpu_index = 0;
    bool option = false;
    bool is_stereo = false;

    PerspectiveShadowMapManager(double minimum_x, double maximum_x, double minimum_y, double maximum_y, double minimum_z, double maximum_z);
    PerspectiveShadowMapManager(PerspectiveShadowMapManager const&) = delete;
    PerspectiveShadowMapManager& operator=(PerspectiveShadowMapManager const&) = delete;
    ~PerspectiveShadowMapManager();
    bool configure(bool requested_option, std::int32_t requested_resolution, std::int32_t requested_split_count, std::int32_t requested_gpu_count);
    void reset_resources();
    void invalidate_caches();
    std::int32_t request_compute(ViewState const* view, bool stereo);
    void store_camera_view(ViewState const* view, bool stereo);
    void pass_matrix(std::size_t index, Matrix4x4<float>& matrix) const;
    bool compute_split_matrices(double minimum_near, Matrix4x4<double> const& camera_matrix, Vector3<double> const& light,
                                Vector4<float> const& tangents, ShadowSplitRange const& range, Matrix4x4<float>& view_projection,
                                Matrix4x4<float>& focused_view_projection);
    std::int32_t update_splits();
    void compute();
    void prepare_pass(std::int32_t pass);
    void compute_pass(std::int32_t pass);
    void select_gpu(std::int32_t gpu_index);
    void remove_last_spot_shadow_map();
    bool resize_spot_shadow_maps(std::int32_t size, std::int32_t update_frequency, bool force);
    void begin_sun_shadow_passes(RendererContext* context);
    VisibleObjectList const* prepare_sun_shadow_pass(RendererContext* context, std::int32_t pass, ViewState** pass_view);
    void finish_sun_shadow_pass(RendererContext* context, std::int32_t pass);
    void end_sun_shadow_passes(RendererContext* context, ViewState* view_state, bool force);
    void begin_spot_shadow_passes(RendererContext* context, ViewState* view_state);
    void end_spot_shadow_passes(RendererContext* context, ViewState* view_state, bool force);
    void prepare_spot_shadow(RendererContext* context, std::int32_t index, ViewState* view_state, LightEntity* light, bool bind);
    bool create_resources(Renderer* renderer, RendererContext* context, std::int32_t resolution, std::int32_t split_count, std::int32_t gpu_count);
    ShadowCacheEntry& spot_cache_entry(std::int32_t index);
    static inline float ride_camera_weight = 0.0f;
    static PerspectiveShadowMapManager* instance();
    static std::unique_ptr<PerspectiveShadowMapManager>& instance_owner();
    static void destroy_instance();

private:
    bool fail(LogLevel level, char const* message);
    bool create_split(std::size_t index, Renderer* renderer, RendererContext* context, std::int32_t split_resolution, TextureFlag texture_flags);
    static void compute_shadow_matrices(ShadowMatrices& matrices, std::array<Vector3<double>, 8> const& corners, Vector3<double> const& eye,
                                        Vector3<double> const& light, Vector3<double> const& view, bool perspective, bool body_direction, double near);
    static void clear_depth_and_stencil_buffers(RendererContext* context);
    static void bind_shadow_target(RendererContext* context, FrameBuffer* target, gui::Rect const& target_viewport);
};

struct PerspectiveShadowMapManager::ComputeRunnable : BackgroundJob {
    PerspectiveShadowMapManager* manager = nullptr;

    void run() override;
};

struct PerspectiveShadowMapManager::ComputePassRunnable : BackgroundJob {
    PerspectiveShadowMapManager* manager = nullptr;
    std::int32_t pass = 0;

    void run() override;
};
}
