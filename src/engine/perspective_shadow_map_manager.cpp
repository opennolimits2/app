#include "engine/perspective_shadow_map_manager.hpp"

#include "engine/allege.hpp"
#include "engine/background_job.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/engine_option.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/graph_tools.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/light.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/main_view.hpp"
#include "engine/octree.hpp"
#include "engine/pixel_format.hpp"
#include "engine/program_environment.hpp"
#include "engine/projection.hpp"
#include "engine/render_buffer.hpp"
#include "engine/render_targets.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/shadow.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/shadow_matrices.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace engine {
namespace {
constexpr float MINIMUM_SPLIT_EXTENT = 1e-4f;

constexpr std::uint8_t IDENTITY_MATRIX_PROPERTIES = 2;

Matrix4x4<float> identity_matrix() {
    return {.columns = {{
                {.x = 1, .y = 0, .z = 0, .w = 0},
                {.x = 0, .y = 1, .z = 0, .w = 0},
                {.x = 0, .y = 0, .z = 1, .w = 0},
                {.x = 0, .y = 0, .z = 0, .w = 1},
            }}};
}

void remap_depth(Matrix4x4<float>& matrix) {
    for (auto& column : matrix.columns) {
        column.z = (column.z + column.w) * 0.5f;
    }
}

void include_corner(Vector3<double> const& corner, Vector3<double>& minimum, Vector3<double>& maximum) {
    if (corner.x < minimum.x) {
        minimum.x = corner.x;
    }
    if (corner.x > maximum.x) {
        maximum.x = corner.x;
    }
    if (corner.y < minimum.y) {
        minimum.y = corner.y;
    }
    if (corner.y > maximum.y) {
        maximum.y = corner.y;
    }
    if (corner.z < minimum.z) {
        minimum.z = corner.z;
    }
    if (corner.z > maximum.z) {
        maximum.z = corner.z;
    }
}
}

std::int32_t PerspectiveShadowMapManager::request_compute(ViewState const* view, bool stereo) {
    auto const count = split_count;
    if (count == 0) {
        return 0;
    }
    store_camera_view(view, stereo);
    if (compute_job == nullptr) {
        auto* const created = new ComputeRunnable;
        created->manager = this;
        compute_job.reset(created);
    }
    compute_job->enqueue(BackgroundJobPriority::urgent);
    return count * 2;
}

void PerspectiveShadowMapManager::store_camera_view(ViewState const* view, bool stereo) {
    camera_view.assign(*view);
    is_stereo = stereo;
}

void PerspectiveShadowMapManager::pass_matrix(std::size_t index, Matrix4x4<float>& matrix) const {
    auto const count = static_cast<std::size_t>(static_cast<std::int64_t>(split_count));
    if (index < count) {
        matrix = splits[index].view_projection;
        return;
    }
    if (index >= count << 1) {
        return;
    }
    matrix = splits[index - count].focused_view_projection;
}

bool PerspectiveShadowMapManager::compute_split_matrices(double minimum_near, Matrix4x4<double> const& camera_matrix, Vector3<double> const& light,
                                                         Vector4<float> const& tangents, ShadowSplitRange const& range,
                                                         Matrix4x4<float>& view_projection, Matrix4x4<float>& focused_view_projection) {
    auto camera = camera_matrix;
    auto const view_direction = normalized(Vector3<double>{.x = -camera.columns[2].x, .y = -camera.columns[2].y, .z = -camera.columns[2].z});
    auto const perspective = dot(light, view_direction) < 0.995 && range.perspective_allowed;
    auto near = range.near;
    auto far = range.far;
    auto const original_near = static_cast<double>(near);
    if (perspective && original_near < minimum_near) {
        auto const offset = minimum_near - original_near;
        auto const forward = normalized(camera.rotate_vector({.x = 0, .y = 0, .z = -1}));
        auto const position = Vector3<double>{.x = camera.columns[3].x, .y = camera.columns[3].y, .z = camera.columns[3].z} - forward * offset;
        camera.columns[3].x = position.x;
        camera.columns[3].y = position.y;
        camera.columns[3].z = position.z;
        near = static_cast<float>(offset + original_near);
        far = static_cast<float>(offset + static_cast<double>(far));
    }
    auto const negative_near = static_cast<double>(-near);
    auto const negative_far = static_cast<double>(-far);
    auto const near_left = negative_near * static_cast<double>(tangents.x);
    auto const near_right = static_cast<double>(near * tangents.y);
    auto const near_bottom = negative_near * static_cast<double>(tangents.w);
    auto const near_top = static_cast<double>(near * tangents.z);
    auto const far_left = negative_far * static_cast<double>(tangents.x);
    auto const far_right = static_cast<double>(far * tangents.y);
    auto const far_bottom = negative_far * static_cast<double>(tangents.w);
    auto const far_top = static_cast<double>(far * tangents.z);
    std::array<Vector3<double>, 8> corners = {{
        {.x = near_left, .y = near_bottom, .z = negative_near},
        {.x = near_right, .y = near_bottom, .z = negative_near},
        {.x = near_right, .y = near_top, .z = negative_near},
        {.x = near_left, .y = near_top, .z = negative_near},
        {.x = far_left, .y = far_bottom, .z = negative_far},
        {.x = far_right, .y = far_bottom, .z = negative_far},
        {.x = far_right, .y = far_top, .z = negative_far},
        {.x = far_left, .y = far_top, .z = negative_far},
    }};
    for (auto& corner : corners) {
        corner = camera.transform_point(corner);
    }
    bounds_minimum = corners[0];
    bounds_maximum = corners[0];
    for (std::size_t index = 1; index < corners.size(); ++index) {
        include_corner(corners[index], bounds_minimum, bounds_maximum);
    }
    if (bounds_minimum.x < scene_minimum.x) {
        bounds_minimum.x = scene_minimum.x;
    }
    if (bounds_maximum.x > scene_maximum.x) {
        bounds_maximum.x = scene_maximum.x;
    }
    if (bounds_minimum.y < scene_minimum.y) {
        bounds_minimum.y = scene_minimum.y;
    }
    if (bounds_maximum.y > scene_maximum.y) {
        bounds_maximum.y = scene_maximum.y;
    }
    if (bounds_minimum.z < scene_minimum.z) {
        bounds_minimum.z = scene_minimum.z;
    }
    if (bounds_maximum.z > scene_maximum.z) {
        bounds_maximum.z = scene_maximum.z;
    }
    auto const degenerate_x = bounds_maximum.x - bounds_minimum.x < MINIMUM_SPLIT_EXTENT;
    auto const degenerate_y = bounds_maximum.y - bounds_minimum.y < MINIMUM_SPLIT_EXTENT;
    auto const degenerate_z = bounds_maximum.z - bounds_minimum.z < MINIMUM_SPLIT_EXTENT;
    if (degenerate_x || degenerate_y || degenerate_z) {
        view_projection = identity_matrix();
        focused_view_projection = identity_matrix();
        return false;
    }
    auto const eye = Vector3<double>{.x = camera.columns[3].x, .y = camera.columns[3].y, .z = camera.columns[3].z};
    ShadowMatrices matrices;
    compute_shadow_matrices(matrices, corners, eye, light, view_direction, perspective, true, static_cast<double>(near));
    Matrix4x4<double> light_view_projection;
    multiply_double_matrix4x4(matrices.projection, matrices.view, light_view_projection);
    convert_matrix4x4<float, double>(light_view_projection, view_projection);
    Matrix4x4<double> inverse_projection;
    invert_matrix4x4(matrices.projection, inverse_projection);
    std::array<Vector3<double>, 8> light_corners;
    GraphTools::frustum_corners(light_corners, inverse_projection);
    auto const focus_near = static_cast<double>(range.focus.x);
    auto const focus_far = static_cast<double>(range.focus.y);
    std::array<Vector3<double>, 8> focus;
    for (std::size_t edge = 0; edge < 4; ++edge) {
        auto const direction = normalized(light_corners[edge + 4] - light_corners[edge]);
        focus[edge] = light_corners[edge] + direction * focus_near;
        focus[edge + 4] = light_corners[edge] + direction * focus_far;
    }
    for (auto& point : focus) {
        point = matrices.projection.transform_point_projective(point);
    }
    auto const fit = cubic_hull(focus.data(), static_cast<std::int32_t>(focus.size())).scale_translate_to_fit();
    Matrix4x4<double> focused;
    multiply_double_matrix4x4(fit, light_view_projection, focused);
    convert_matrix4x4<float, double>(focused, focused_view_projection);
    return true;
}

std::int32_t PerspectiveShadowMapManager::update_splits() {
    Matrix4x4<double> camera_matrix;
    convert_to_matrix4x4<double, float>(camera_view.camera, camera_matrix);
    auto const& tangents = camera_view.tangents;
    auto const width = tangents.x + tangents.y;
    auto const height = tangents.z + tangents.w;
    auto const extent = width < height ? height : width;
    splits[0].far = split_far_curves[0].evaluate(extent);
    auto const count = split_count;
    splits[1].far = split_far_curves[1].evaluate(extent);
    splits[2].far = split_far_curves[2].evaluate(extent);
    auto const minimum_near = static_cast<double>(minimum_near_curve.evaluate(extent));
    auto const camera_near = camera_view.near;
    splits[0].near = camera_near;
    auto const light = normalized(Vector3<double>{
        .x = static_cast<double>(-light_direction.x),
        .y = static_cast<double>(-light_direction.y),
        .z = static_cast<double>(-light_direction.z),
    });
    if (count <= 0) {
        return count;
    }
    ShadowSplitRange const first_range = {
        .near = camera_near,
        .far = splits[0].far,
        .focus = focus_range,
        .perspective_allowed = splits[0].perspective_allowed,
        .index = 0,
    };
    auto const first_valid = compute_split_matrices(minimum_near, camera_matrix, light, camera_view.tangents, first_range, splits[0].view_projection,
                                                    splits[0].focused_view_projection);
    splits[0].valid = first_valid;
    if (depth_range_zero_to_one()) {
        remap_depth(splits[0].view_projection);
        remap_depth(splits[0].focused_view_projection);
    }
    for (std::int32_t index = 1; index < count; ++index) {
        auto& split = splits[static_cast<std::size_t>(index)];
        split.near = split.overlap * splits[static_cast<std::size_t>(index - 1)].far;
        ShadowSplitRange const range = {
            .near = split.near,
            .far = split.far,
            .focus = focus_range,
            .perspective_allowed = split.perspective_allowed,
            .index = static_cast<std::uint8_t>(index),
        };
        auto const valid = compute_split_matrices(minimum_near, camera_matrix, light, camera_view.tangents, range, split.view_projection,
                                                  split.focused_view_projection);
        split.valid = valid;
        if (depth_range_zero_to_one()) {
            remap_depth(split.view_projection);
            remap_depth(split.focused_view_projection);
        }
    }
    return count;
}

void PerspectiveShadowMapManager::compute() {
    auto const count = update_splits();
    splits_ready.post();
    if (count > 0) {
        auto const pass_count = std::max(count * 2, 2);
        for (std::int32_t pass = 1; pass < pass_count; ++pass) {
            auto& job = pass_jobs[static_cast<std::size_t>(pass - 1)];
            if (job != nullptr) {
                job->wait_until_finished();
            } else {
                auto* const created = new ComputePassRunnable;
                created->manager = this;
                created->pass = pass;
                job.reset(created);
            }
            job->enqueue(BackgroundJobPriority::urgent);
        }
    }
    compute_pass(0);
}

void PerspectiveShadowMapManager::prepare_pass(std::int32_t pass) {
    auto const level_of_detail_bias = camera_view.level_of_detail_distance_bias;
    auto level_of_detail_scale = camera_view.level_of_detail_distance_scale;
    auto const saved_level_of_detail_position = camera_view.level_of_detail_position;
    auto const saved_view_direction = camera_view.view_direction;
    auto const identity = Matrix4x3rm<float>::identity();
    auto& target = passes[static_cast<std::size_t>(pass)];
    target.objects.clear();
    target.view.assign(camera_view);
    auto const& split = splits[static_cast<std::size_t>(pass >> 1)];
    if (!split.valid) {
        return;
    }
    target.view.viewport = viewport;
    auto const matrix_properties = IDENTITY_MATRIX_PROPERTIES;
    target.view.set_view(identity, matrix_properties);
    auto pass_key = target.view.pass_key;
    auto const focused = (pass & 1) == 0;
    if (focused) {
        target.view.set_projection(split.focused_view_projection);
        level_of_detail_scale = level_of_detail_scale + level_of_detail_scale;
    } else {
        target.view.set_projection(split.view_projection);
        target.view.level_of_detail_position = saved_level_of_detail_position;
        target.view.view_direction = saved_view_direction;
    }
    target.view.level_of_detail_distance_bias = level_of_detail_bias;
    target.view.level_of_detail_distance_scale = level_of_detail_scale;
    pass_key.flags = with_flag(pass_key.flags, ViewPassFlag::focused, focused);
    target.view.pass_key = pass_key;
    if (auto const* octree = scene_octree().get(); octree != nullptr) {
        octree->root->collect_render_objects(&target.view, target.view.active_plane_mask, &target.objects);
    }
    auto const* secondary = secondary_octree().get();
    if (secondary == nullptr || !secondary->has_objects()) {
        return;
    }
    auto const clipped = target.view.clipped(false);
    secondary->root->collect_render_objects(&clipped, clipped.active_plane_mask, &target.objects);
}

void PerspectiveShadowMapManager::compute_pass(std::int32_t pass) {
    prepare_pass(pass);
    pass_ready[static_cast<std::size_t>(pass)].post();
}

void PerspectiveShadowMapManager::ComputeRunnable::run() {
    manager->compute();
}

void PerspectiveShadowMapManager::ComputePassRunnable::run() {
    manager->compute_pass(pass);
}

std::unique_ptr<PerspectiveShadowMapManager>& PerspectiveShadowMapManager::instance_owner() {
    static std::unique_ptr<PerspectiveShadowMapManager> manager;
    return manager;
}

PerspectiveShadowMapManager* PerspectiveShadowMapManager::instance() {
    return instance_owner().get();
}

namespace {
constexpr std::int32_t MAXIMUM_SPOT_SHADOW_COUNT = 0x20;

constexpr std::int32_t FIRST_SPOT_SHADOW_TEXTURE_SLOT = 0xf;

constexpr std::int32_t FIRST_SPLIT_TEXTURE_SLOT = 3;

constexpr std::int32_t MINIMUM_SPLIT_COUNT = 1;

constexpr std::int32_t MAXIMUM_SPLIT_COUNT = 3;

constexpr TextureFlag texture_flags_base = clamped_texture_flags | TextureFlag::point_filter;

constexpr TextureFlag texture_flags_alternate = clamped_texture_flags;

constexpr TextureFlag texture_flags_with_option = TextureFlag::depth_without_compare;

constexpr TextureFlag texture_flags_without_option = TextureFlag::depth_compare;

constexpr std::array<FloatCurveKey, 5> MINIMUM_NEAR_KEYS = {{
    {.position = 0.904947f, .value = 0.35f},
    {.position = 1.34f, .value = 0.45f},
    {.position = 1.68f, .value = 0.6f},
    {.position = 1.94989f, .value = 0.8f},
    {.position = 3.377309f, .value = 1.2f},
}};

constexpr std::array<std::array<FloatCurveKey, 3>, 3> SPLIT_FAR_KEYS = {{
    {{{.position = 0.904947f, .value = 20.0f}, {.position = 1.94989f, .value = 12.0f}, {.position = 3.377309f, .value = 8.0f}}},
    {{{.position = 0.904947f, .value = 65.0f}, {.position = 1.94989f, .value = 60.0f}, {.position = 3.377309f, .value = 45.0f}}},
    {{{.position = 0.904947f, .value = 300.0f}, {.position = 1.94989f, .value = 250.0f}, {.position = 3.377309f, .value = 180.0f}}},
}};

constexpr std::array<ShadowSplitBias, 3> SPLIT_BIASES = {{
    {.texture_bias = -0.0003f, .ride_texture_bias = -0.0003f, .polygon_offset_factor = 2.0f, .ride_polygon_offset_factor = 3.0f, .shader_offset = -0.001f},
    {.texture_bias = 0.0f, .ride_texture_bias = 0.0f, .polygon_offset_factor = 2.0f, .ride_polygon_offset_factor = 2.0f, .shader_offset = 0.0f},
    {.texture_bias = 0.0f, .ride_texture_bias = 0.0f, .polygon_offset_factor = 2.0f, .ride_polygon_offset_factor = 2.0f, .shader_offset = 0.0f},
}};

constexpr std::array<float, 3> SPLIT_OVERLAPS = {0.0f, 0.85f, 0.95f};
}

bool PerspectiveShadowMapManager::fail(LogLevel level, char const* message) {
    log_leveled(level, "%s", message);
    reset_resources();
    return false;
}

namespace {
bool create_color_buffer(ShadowSplit& split, std::size_t index, gui::Size const& size) {
    if (index == 0) {
        log_leveled(LogLevel::detail, "%s", "Trying RGBX8...\n");
    }
    split.color_buffer = create_shared_render_buffer(PixelFormat::rgbx8, false, &size, 0, 0);
    if (split.color_buffer != nullptr) {
        return true;
    }
    if (index == 0) {
        log_leveled(LogLevel::detail, "%s", "Trying RGBA8...\n");
    }
    split.color_buffer = create_shared_render_buffer(PixelFormat::rgba8, false, &size, 0, 0);
    return split.color_buffer != nullptr;
}
}

bool PerspectiveShadowMapManager::create_split(std::size_t index, Renderer* renderer, RendererContext* context, std::int32_t split_resolution,
                                               TextureFlag texture_flags) {
    auto& split = splits[index];
    split.render_target = renderer->create_frame_buffer(FrameBufferUsage::shadow_map);
    if (split.render_target == nullptr) {
        return fail(LogLevel::detail, "ShadowManager: Error while creating framebuffer object\n");
    }
    gui::Size const size = {.width = split_resolution, .height = split_resolution};
    auto flags = texture_flags;
    split.global_texture = create_render_texture(&size, PixelFormat::depth24, &flags, 0);
    if (split.global_texture == nullptr) {
        return fail(LogLevel::detail, "ShadowManager: Error while creating depth texture 1\n");
    }
    auto* const frame_buffer = split.render_target.get();
    frame_buffer->begin_modify();
    frame_buffer->attach_depth_texture(context, &split.global_texture);
    if (frame_buffer->check_status(context, false) == FrameBufferStatus::incomplete) {
        log_leveled(LogLevel::detail, "%s", "Framebuffer is incomplete without color buffer.\nTry again with a simple color buffer...\n");
        if (!create_color_buffer(split, index, size)) {
            frame_buffer->end_modify(context);
            log_detail("ShadowManager: Error while creating color renderbuffer object\n");
            reset_resources();
            return false;
        }
        if (index == 0) {
            log_leveled(LogLevel::detail, "%s", "...success\n");
        }
        frame_buffer->attach_color_render_buffer(context, &split.color_buffer, 0);
    }
    if (frame_buffer->check_status(context, true) != FrameBufferStatus::complete) {
        frame_buffer->end_modify(context);
        return fail(LogLevel::warning, "ShadowManager: Shadows not available\n");
    }
    log_leveled(LogLevel::detail, "%s", "ShadowManager: FrameBuffer is okay\n");
    frame_buffer->end_modify(context);
    return true;
}

bool PerspectiveShadowMapManager::create_resources(Renderer* renderer, RendererContext* context, std::int32_t resolution, std::int32_t split_count,
                                                   std::int32_t gpu_count) {
    if (resolution < 1 || split_count < MINIMUM_SPLIT_COUNT || split_count > MAXIMUM_SPLIT_COUNT) {
        log_detail("ShadowManager: Cannot create shadow manager because of invalid parameters: %d, %d\n", resolution, split_count);
        reset_resources();
        return false;
    }
    if (!Renderer::instance()->get_boolean(RendererBoolean::frame_buffer_objects)) {
        return fail(LogLevel::detail, "ShadowManager: Cannot create shadow map because of lack of frame buffer objects\n");
    }
    if (!Renderer::instance()->get_boolean(RendererBoolean::hardware_shadow_mapping)) {
        return fail(LogLevel::detail, "ShadowManager: Cannot create shadow map because of lack of hardware shadow mapping support\n");
    }
    auto const alternate_flags = Renderer::instance()->get_boolean(RendererBoolean::hardware_shadow_mapping_pcf);
    auto const texture_flags = (alternate_flags ? texture_flags_alternate : texture_flags_base) |
                               (option ? texture_flags_with_option : texture_flags_without_option);
    for (std::size_t index = 0; index < static_cast<std::size_t>(split_count); ++index) {
        if (!create_split(index, renderer, context, resolution, texture_flags)) {
            return false;
        }
    }
    this->split_count = split_count;
    this->resolution = resolution;
    this->gpu_count = gpu_count;
    viewport = {.x = 0, .y = 0, .width = resolution, .height = resolution};
    set_global_texture(FIRST_SPLIT_TEXTURE_SLOT, splits[0].global_texture);
    if (split_count != 1) {
        set_global_texture(FIRST_SPLIT_TEXTURE_SLOT + 1, splits[1].global_texture);
        if (split_count != 2) {
            set_global_texture(FIRST_SPLIT_TEXTURE_SLOT + 2, splits[2].global_texture);
        }
    }
    gpu_index = -1;
    select_gpu(0);
    log_leveled(LogLevel::detail, "%s", "ShadowManager: success!\n");
    return true;
}

PerspectiveShadowMapManager::PerspectiveShadowMapManager(double minimum_x, double maximum_x, double minimum_y, double maximum_y, double minimum_z,
                                                         double maximum_z)
    : bounds_minimum{.x = minimum_x, .y = minimum_y, .z = minimum_z},
      bounds_maximum{.x = maximum_x, .y = maximum_y, .z = maximum_z},
      scene_minimum{.x = minimum_x, .y = minimum_y, .z = minimum_z},
      scene_maximum{.x = maximum_x, .y = maximum_y, .z = maximum_z} {
    for (std::size_t index = 0; index < splits.size(); ++index) {
        splits[index].overlap = SPLIT_OVERLAPS[index];
        splits[index].bias = SPLIT_BIASES[index];
    }
    minimum_near_curve.set_keys(MINIMUM_NEAR_KEYS);
    for (std::size_t index = 0; index < split_far_curves.size(); ++index) {
        split_far_curves[index].set_keys(SPLIT_FAR_KEYS[index]);
    }
}

bool PerspectiveShadowMapManager::configure(bool requested_option, std::int32_t requested_resolution, std::int32_t requested_split_count,
                                            std::int32_t requested_gpu_count) {
    reset_resources();
    option = requested_option;
    auto* const renderer = Renderer::instance();
    RendererContextLock const lock(renderer);
    return create_resources(renderer, lock.context, requested_resolution, requested_split_count, requested_gpu_count);
}

void PerspectiveShadowMapManager::select_gpu(std::int32_t requested_index) {
    ASSERT(requested_index >= 0 && gpu_count > requested_index);
    if (gpu_index == requested_index) {
        return;
    }
    gpu_index = requested_index;
    auto const count = spot_shadow_count;
    if (count > MAXIMUM_SPOT_SHADOW_COUNT) {
        Tools::intern_error("Not enough spot shadow depth constants");
    }
    for (std::int32_t index = 0; index < count; ++index) {
        auto const entry_index = static_cast<std::int64_t>(gpu_count) * static_cast<std::int64_t>(index);
        auto const entry_count = static_cast<std::uint64_t>(cache_entries.size());
        ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(entry_index), entry_count);
        set_global_texture(FIRST_SPOT_SHADOW_TEXTURE_SLOT + index, cache_entries[entry_index].depth_texture);
    }
}

void PerspectiveShadowMapManager::remove_last_spot_shadow_map() {
    auto const previous = spot_shadow_count;
    if (previous < 1) {
        return;
    }
    spot_shadow_count = previous - 1;
    release_global_textures(previous + 0xe, 1);
    for (std::int32_t index = 0; index < gpu_count; ++index) {
        cache_entries.pop_back();
    }
}

void PerspectiveShadowMapManager::reset_resources() {
    for (std::size_t index = 0; index < splits.size(); ++index) {
        auto& split = splits[index];
        split.render_target.reset();
        split.color_buffer.reset();
        if (split.global_texture != nullptr) {
            split.global_texture.reset();
            release_global_textures(static_cast<std::int32_t>(3 + index), 1);
        }
    }
    cache_entries.clear();
    release_global_textures(0xf, static_cast<std::size_t>(spot_shadow_count));
    release_global_textures(0xd, 1);
    split_count = 0;
    resolution = 0;
    viewport = {};
    spot_shadow_count = 0;
    gpu_count = 0;
    gpu_index = 0;
    option = false;
    saved_render_target.reset();
}

void PerspectiveShadowMapManager::invalidate_caches() {
    for (auto& entry : cache_entries) {
        entry.dirty = true;
        entry.light_entity_id = 0;
        entry.render_layer_mask = 0;
    }
}

PerspectiveShadowMapManager::~PerspectiveShadowMapManager() {
    reset_resources();
    for (auto index = pass_jobs.size(); index != 0; --index) {
        pass_jobs[index - 1].reset();
    }
    compute_job.reset();
}

namespace {
constexpr std::int32_t SPLIT_TEXTURE_COUNT = 3;
}

void PerspectiveShadowMapManager::clear_depth_and_stencil_buffers(RendererContext* context) {
    auto const buffers = ClearBuffer::depth | ClearBuffer::stencil;
    context->clear(&buffers, 0, 0);
}

void PerspectiveShadowMapManager::bind_shadow_target(RendererContext* context, FrameBuffer* target, gui::Rect const& target_viewport) {
    RenderTargetClear const clear_buffers{};
    context->set_render_target(target, &target_viewport, &clear_buffers);
}

void PerspectiveShadowMapManager::begin_sun_shadow_passes(RendererContext* context) {
    if (split_count == 0) {
        return;
    }
    auto const identity = Matrix4x3rm<float>::identity();
    Renderer::set_current_matrices(nullptr, &identity, CurrentMatricesFlag::model_view_is_similarity);
    saved_render_target = IntrusivePointer<FrameBuffer>::retained(context->get_render_target());
    auto depth_flag = 0.0f;
    if (engine_option(EngineOption::high_quality_shadows)) {
        if (auto& cached = cached_shadow_map_resolution(); cached != resolution) {
            cached = resolution;
            auto const texel = 2 / static_cast<float>(resolution);
            shadow_sample_offsets_constant = {
                texel * 0.0f,
                texel,
                0.70710677f * texel,
                0.70710677f * texel,
                texel,
                -4.371139e-8f * texel,
                0.70710677f * texel,
                -0.70710677f * texel,
                -8.742278e-8f * texel,
                -texel,
                -0.7071069f * texel,
                -0.70710665f * texel,
                -texel,
                1.1924881e-8f * texel,
                -0.70710653f * texel,
                texel * 0.707107f,
            };
            renderer_state_bits() |= RendererStateBit::shadow_sample_offsets;
        }
        depth_flag = 1.0f;
    }
    release_global_textures(FIRST_SPLIT_TEXTURE_SLOT, SPLIT_TEXTURE_COUNT);
    splits_ready.wait();
    auto const one = 1.0f;
    auto const focus = fade_out_distance;
    auto const inverse_focus = one / focus;
    auto const last_far = splits[2].far;
    auto const focus_offset = -(last_far - focus) / focus;
    auto const middle_near = splits[1].near;
    auto const first_far = splits[0].far;
    auto const first_overlap = first_far - middle_near;
    auto const inverse_first_overlap = one / first_overlap;
    auto const middle_far = splits[1].far;
    auto const last_near = splits[2].near;
    auto const middle_overlap = middle_far - last_near;
    std::array<Vector4<float>, 3> constants = {{
        {.x = inverse_focus, .y = focus_offset, .z = inverse_first_overlap, .w = depth_flag},
        {.x = first_far, .y = middle_far, .z = last_far, .w = middle_near},
        {.x = splits[0].bias.shader_offset, .y = splits[1].bias.shader_offset, .z = last_near, .w = one / middle_overlap},
    }};
    std::array<Matrix4x4<float>, 3> matrices;
    for (std::size_t index = 0; index < matrices.size(); ++index) {
        auto const weight = ride_camera_weight;
        auto const& bias = splits[index].bias;
        auto const texture_bias = bias.texture_bias * (one - weight) + weight * bias.ride_texture_bias;
        Matrix4x4<float> bias_matrix;
        texture_bias_matrix(bias_matrix, texture_bias, resolution, resolution);
        multiply_matrix4x4_dispatched(bias_matrix, splits[index].view_projection, matrices[index]);
    }
    shadow_world_matrices() = matrices;
    mutable_shadow_consts_state() = constants;
    renderer_state_bits() |= RendererStateBit::shadow_constants;
}

VisibleObjectList const* PerspectiveShadowMapManager::prepare_sun_shadow_pass(RendererContext* context, std::int32_t pass, ViewState** pass_view) {
    pass_ready[static_cast<std::size_t>(pass)].wait();
    auto& pass_state = passes[static_cast<std::size_t>(pass)];
    auto& split = splits[static_cast<std::size_t>(pass >> 1)];
    auto const valid = split.valid;
    if ((pass & 1) == 0) {
        if (!valid) {
            bind_shadow_target(context, split.render_target.get(), viewport);
            context->insert_marker("ShadowMgrBeginPass: Clear depth");
            clear_depth_and_stencil_buffers(context);
            *pass_view = nullptr;
            return nullptr;
        }
        bind_shadow_target(context, split.render_target.get(), viewport);
        Renderer::set_current_matrices(&pass_state.view.projection, nullptr, CurrentMatricesFlag::projection_only);
        context->insert_marker("ShadowMgrBeginPass: Clear depth");
        clear_depth_and_stencil_buffers(context);
        context->set_depth_range(0.0f, 0.0001f);
    } else {
        if (!valid) {
            *pass_view = nullptr;
            return nullptr;
        }
        Renderer::set_current_matrices(&pass_state.view.projection, nullptr, CurrentMatricesFlag::projection_only);
        context->set_depth_range(0.0f, 1.0f);
        auto const weight = ride_camera_weight;
        auto const& bias = split.bias;
        auto const offset_factor = bias.polygon_offset_factor * (1.0f - weight) + weight * bias.ride_polygon_offset_factor;
        context->set_polygon_offset(true, offset_factor, 2.0f);
    }
    *pass_view = &pass_state.view;
    return &pass_state.objects;
}

void PerspectiveShadowMapManager::finish_sun_shadow_pass(RendererContext* context, std::int32_t pass) {
    if ((pass & 1) == 0) {
        return;
    }
    context->set_polygon_offset(false, 0.0f, 0.0f);
}

void PerspectiveShadowMapManager::end_sun_shadow_passes(RendererContext* context, ViewState* view_state, bool force) {
    Renderer::set_current_matrices(&view_state->projection, &view_state->view,
                         has_flag(view_state->flags, ViewStateFlag::similarity) ? CurrentMatricesFlag::model_view_is_similarity : CurrentMatricesFlag{});
    if (force) {
        bind_shadow_target(context, saved_render_target.get(), view_state->viewport);
    }
    saved_render_target.reset();
    set_global_texture(FIRST_SPLIT_TEXTURE_SLOT, splits[0].global_texture);
    set_global_texture(FIRST_SPLIT_TEXTURE_SLOT + 1, splits[1].global_texture);
    set_global_texture(FIRST_SPLIT_TEXTURE_SLOT + 2, splits[2].global_texture);
    compute_job->wait_until_finished();
}

namespace {
constexpr std::int32_t MAXIMUM_SPOT_SHADOW_COUNT_INDEX = 0x1f;

constexpr std::int32_t SPOT_SHADOW_DEPTH_SLOT = 0xd;

constexpr float SHADOW_POLYGON_OFFSET = 2.0f;
}

ShadowCacheEntry& PerspectiveShadowMapManager::spot_cache_entry(std::int32_t index) {
    auto const entry_index = static_cast<std::int64_t>(gpu_count) * static_cast<std::int64_t>(index);
    auto const entry_count = static_cast<std::uint64_t>(cache_entries.size());
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(entry_index), entry_count);
    return cache_entries[entry_index];
}

void PerspectiveShadowMapManager::begin_spot_shadow_passes(RendererContext* context, ViewState* view_state) {
    saved_render_target = IntrusivePointer<FrameBuffer>::retained(context->get_render_target());
    camera_view.assign(*view_state);
    release_global_textures(SPOT_SHADOW_DEPTH_SLOT, 1);
    release_global_textures(FIRST_SPOT_SHADOW_TEXTURE_SLOT, static_cast<std::size_t>(spot_shadow_count));
    auto const identity = Matrix4x3rm<float>::identity();
    Renderer::set_current_matrices(nullptr, &identity, CurrentMatricesFlag::model_view_is_similarity);
    std::uint8_t const properties = 2;
    view_state->set_view(identity, properties);
    context->set_polygon_offset(true, SHADOW_POLYGON_OFFSET, SHADOW_POLYGON_OFFSET);
}

void PerspectiveShadowMapManager::end_spot_shadow_passes(RendererContext* context, ViewState* view_state, bool force) {
    view_state->assign(camera_view);
    Renderer::set_current_matrices(&view_state->projection, &view_state->view,
                         has_flag(view_state->flags, ViewStateFlag::similarity) ? CurrentMatricesFlag::model_view_is_similarity : CurrentMatricesFlag{});
    if (force) {
        RenderTargetClear const clear_buffers{};
        context->set_render_target(saved_render_target.get(), &view_state->viewport, &clear_buffers);
    }
    saved_render_target.reset();
    context->set_polygon_offset(false, 0.0f, 0.0f);
    for (std::int32_t index = 0; index < spot_shadow_count; ++index) {
        set_global_texture(FIRST_SPOT_SHADOW_TEXTURE_SLOT + index, spot_cache_entry(index).depth_texture);
    }
}

void PerspectiveShadowMapManager::prepare_spot_shadow(RendererContext* context, std::int32_t index, ViewState* view_state, LightEntity* light, bool bind) {
    auto& entry = spot_cache_entry(index);
    auto const resolution = entry.slot_index;
    Matrix4x4<float> light_matrix;
    multiply_matrix4x4_dispatched(light->projection, light->view, light_matrix);
    if (depth_range_zero_to_one()) {
        auto& columns = light_matrix.columns;
        columns[0].z = (columns[0].z + columns[0].w) * 0.5f;
        columns[1].z = (columns[1].z + columns[1].w) * 0.5f;
        auto const third = columns[2].z + columns[2].w;
        auto const fourth = columns[3].z + columns[3].w;
        columns[2].z = third * 0.5f;
        columns[3].z = fourth * 0.5f;
    }
    if (bind) {
        gui::Rect const rectangle = {.x = 0, .y = 0, .width = resolution, .height = resolution};
        RenderTargetClear const clear_buffers{};
        context->set_render_target(entry.render_target.get(), &rectangle, &clear_buffers);
        view_state->viewport = rectangle;
        auto const buffers = ClearBuffer::depth | ClearBuffer::stencil;
        context->clear(&buffers, 0, 0);
        view_state->set_projection(light_matrix);
        Renderer::set_current_matrices(&light_matrix, nullptr, CurrentMatricesFlag::projection_only);
    }
    Matrix4x4<float> bias_matrix;
    texture_bias_matrix(bias_matrix, -0.0001f, resolution, resolution);
    multiply_matrix4x4_dispatched(bias_matrix, light_matrix, light->shadow_texture_matrix);
    light->shadow_slot = index + FIRST_SPOT_SHADOW_TEXTURE_SLOT;
}

bool PerspectiveShadowMapManager::resize_spot_shadow_maps(std::int32_t size, std::int32_t update_frequency, bool force) {
    ASSERT(update_frequency >= 1);
    if (size < 1 || spot_shadow_count > MAXIMUM_SPOT_SHADOW_COUNT_INDEX) {
        return false;
    }
    auto* const renderer = Renderer::instance();
    auto const with_option = option;
    if (!renderer->get_boolean(RendererBoolean::frame_buffer_objects)) {
        log_leveled(LogLevel::detail, "%s", "ShadowManager: Cannot create shadow map because of lack of frame buffer objects\n");
        return false;
    }
    if (!renderer->get_boolean(RendererBoolean::hardware_shadow_mapping)) {
        log_leveled(LogLevel::detail, "%s", "ShadowManager: Cannot create shadow map because of lack of hardware shadow mapping support\n");
        return false;
    }
    auto const texture_flags_value = (renderer->get_boolean(RendererBoolean::hardware_shadow_mapping_pcf) ?texture_flags_alternate : texture_flags_base) |
                                     (with_option ? texture_flags_with_option : texture_flags_without_option);
    RendererContextLock const lock(renderer);
    for (std::int32_t gpu = 0; gpu < gpu_count; ++gpu) {
        cache_entries.emplace_back(ShadowCacheEntry{.update_frequency = 1, .dirty = true});
        auto& entry = cache_entries.back();
        entry.render_target = renderer->create_frame_buffer(FrameBufferUsage::shadow_map);
        auto const fail = [&]() {
            cache_entries.pop_back();
            return false;
        };
        if (entry.render_target == nullptr) {
            log_detail("ShadowManager: Error while creating framebuffer object\n");
            return fail();
        }
        gui::Size const texture_size = {.width = size, .height = size};
        auto flags = texture_flags_value;
        entry.depth_texture = create_render_texture(&texture_size, PixelFormat::depth24, &flags, 0);
        if (entry.depth_texture == nullptr) {
            log_detail("ShadowManager: Error while creating depth texture 1\n");
            return fail();
        }
        auto* const frame_buffer = entry.render_target.get();
        frame_buffer->begin_modify();
        frame_buffer->attach_depth_texture(lock.context, &entry.depth_texture);
        if (frame_buffer->check_status(lock.context, false) == FrameBufferStatus::incomplete) {
            log_detail("Framebuffer is incomplete without color buffer.\nTry again with a color buffer...\n");
            auto color_buffer = create_shared_render_buffer(PixelFormat::rgbx8, false, &texture_size, 0, 0);
            if (color_buffer == nullptr) {
                frame_buffer->end_modify(lock.context);
                log_detail("ShadowManager: Error while creating color renderbuffer object\n");
                return fail();
            }
            frame_buffer->attach_color_render_buffer(lock.context, &color_buffer, 0);
        }
        if (frame_buffer->check_status(lock.context, true) != FrameBufferStatus::complete) {
            frame_buffer->end_modify(lock.context);
            log_leveled(LogLevel::warning, "%s\n", "ShadowManager: Shadows not available");
            return fail();
        }
        if (force) {
            log_leveled(LogLevel::detail, "%s\n", "ShadowManager: FrameBuffer is okay");
        }
        frame_buffer->end_modify(lock.context);
        entry.slot_index = size;
        entry.update_frequency = update_frequency;
    }
    ++spot_shadow_count;
    return true;
}

void PerspectiveShadowMapManager::destroy_instance() {
    if (instance() == nullptr) {
        return;
    }
    log_verbose("Destroying Shadows\n");
    instance_owner().reset();
}
}
