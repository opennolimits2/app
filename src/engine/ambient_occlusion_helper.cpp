#include "engine/ambient_occlusion_helper.hpp"

#include "engine/allege.hpp"
#include "engine/ambient_occlusion_programs.hpp"
#include "engine/chromatic_aberration.hpp"
#include "engine/color.hpp"
#include "engine/depth_of_field_parameters.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/engine_option.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/exposure.hpp"
#include "engine/float_curve.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/game_object.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/main_view.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/post_effect_flags.hpp"
#include "engine/post_effect_passes.hpp"
#include "engine/post_effect_render_states.hpp"
#include "engine/projection.hpp"
#include "engine/render_options.hpp"
#include "engine/render_targets.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shared_resource.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/smaa_manager.hpp"
#include "engine/texture.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/view_state.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::int32_t KERNEL_TEXTURE_WIDTH = 256;

constexpr TextureFlag kernel_texture_flags = clamped_texture_flags | TextureFlag::no_compress | TextureFlag::no_resize;

constexpr float KERNEL_TEXEL_CENTER = 0.5f;

constexpr float KERNEL_TEXEL_ORIGIN = -128.0f;

constexpr TextureFlag blur_texture_flags = clamped_texture_flags;

struct KernelCurve {
    FloatCurve curve{};
};
}

bool AmbientOcclusionHelper::create_blur_texture(std::shared_ptr<Texture>& texture, gui::Size const& size) {
    auto flags = blur_texture_flags;
    texture = create_render_texture(&size, PixelFormat::rgba16_float, &flags, 0);
    return texture != nullptr;
}

bool AmbientOcclusionHelper::create_blur_frame_buffer(IntrusivePointer<FrameBuffer>& frame_buffer, std::shared_ptr<Texture> const& texture) {
    FrameBufferElement const element = {.slot = FrameBufferSlot::color0, .type = FrameBufferElementType::texture, .texture = texture};
    frame_buffer = build_frame_buffer(FrameBufferUsage::postfx, 1, &element);
    return frame_buffer != nullptr;
}

std::shared_ptr<Texture> AmbientOcclusionHelper::acquire_kernel_texture() {
    ScopedSharedResourceKey scoped;
    build_shared_resource_key(scoped.key, ambient_occlusion_kernel_resource_class(), 0, nullptr);
    if (auto cached = get_shared_texture(scoped.key); cached != nullptr) {
        return cached;
    }
    std::vector<std::uint32_t> texels(static_cast<std::size_t>(KERNEL_TEXTURE_WIDTH) * KERNEL_TEXTURE_WIDTH);
    KernelCurve kernel;
    constexpr std::array<std::array<float, 2>, 7> KEYS = {{{1.0f, 0.0f}, {0.95f, 0.06f}, {0.9f, 0.1f}, {0.8f, 0.3f}, {0.7f, 0.5f}, {0.6f, 0.8f}, {0.5f, 1.0f}}};
    for (auto const& [position, value] : KEYS) {
        kernel.curve.set_key(position, value);
    }
    auto const kernel_texel = [](float value) -> std::uint32_t {
        if (!(value > 0)) {
            return 0;
        }
        if (!(value < 1.0f)) {
            return 0xff;
        }
        auto const scaled = value * 255.0f;
        auto const offset = scaled < 0 ? -0.49999997f : KERNEL_TEXEL_CENTER;
        return static_cast<std::uint32_t>(static_cast<std::int32_t>(scaled + offset));
    };
    for (std::int32_t row = 0; row < KERNEL_TEXTURE_WIDTH; ++row) {
        auto const row_offset = static_cast<float>(row) + KERNEL_TEXEL_CENTER + KERNEL_TEXEL_ORIGIN;
        auto const row_square = row_offset * row_offset;
        for (std::int32_t column = 0; column < KERNEL_TEXTURE_WIDTH; ++column) {
            auto const column_offset = static_cast<float>(column) + KERNEL_TEXEL_CENTER + KERNEL_TEXEL_ORIGIN;
            auto const column_square = column_offset * column_offset;
            auto const distance = unit_clamped(std::sqrt(row_square + column_square) / 126.0f);
            auto const occlusion = unit_clamped(1.0f - kernel.curve.evaluate(distance));
            texels[static_cast<std::size_t>(row * KERNEL_TEXTURE_WIDTH + column)] = kernel_texel(occlusion) * 0x1010101;
        }
    }
    BitmapSize const size = {.width = KERNEL_TEXTURE_WIDTH, .height = KERNEL_TEXTURE_WIDTH};
    auto const flags = kernel_texture_flags;
    auto result = create_bitmap_texture(&size, core_profile_context() ? PixelFormat::r8 : PixelFormat::luminance8, &flags, PixelFormat::rgba8,
                                        texels.data(), KERNEL_TEXTURE_WIDTH);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}

void AmbientOcclusionHelper::reset() {
    initialized = false;
    texture_origin_lower_left = false;
    first_blur_frame_buffer.reset();
    first_blur_texture.reset();
    second_blur_frame_buffer.reset();
    second_blur_texture.reset();
    down_sampled_texture.reset();
    down_sampled_frame_buffer.reset();
    post_effect_render_states.reset();
    state.reset();
    programs.reset();
    kernel_texture.reset();
}

AmbientOcclusionHelper::~AmbientOcclusionHelper() {
    reset();
}

bool AmbientOcclusionHelper::initialize(JobState& job, gui::Size const* size, AmbientOcclusionOption const* options) {
    auto const option_flags = *options;
    reset();
    texture_origin_lower_left = !RendererStaticFlags::instance().texture_origin_upper_left;
    gui::Size const quarter = {.width = (size->width + 3) / 4, .height = (size->height + 3) / 4};
    auto const scaled_width = static_cast<double>(quarter.width * 4) / static_cast<double>(size->width);
    auto const scaled_height = static_cast<double>(quarter.height * 4) / static_cast<double>(size->height);
    quarter_scale = {scaled_width, scaled_height};
    inverse_scales = {static_cast<float>(1.0 / scaled_width), static_cast<float>(1.0 / scaled_height),
                      static_cast<float>(1.0 / static_cast<double>(size->width)), static_cast<float>(1.0 / static_cast<double>(size->height))};
    auto const fail = [&](char const* message) {
        if (message != nullptr) {
            job.add_error(message);
        }
        reset();
        return false;
    };
    if (!create_blur_texture(down_sampled_texture, quarter)) {
        return fail("Failed to create render target texture");
    }
    if (!create_blur_frame_buffer(down_sampled_frame_buffer, down_sampled_texture)) {
        return fail("Failed to create DOFDown frame buffer");
    }
    if (!create_blur_texture(first_blur_texture, quarter)) {
        return fail("Failed to create blur texture");
    }
    if (!create_blur_frame_buffer(first_blur_frame_buffer, first_blur_texture)) {
        return fail("Failed to create blur frame buffer");
    }
    if (!create_blur_texture(second_blur_texture, quarter)) {
        return fail("Failed to create blur texture");
    }
    if (!create_blur_frame_buffer(second_blur_frame_buffer, second_blur_texture)) {
        return fail("Failed to create blur frame buffer");
    }
    auto& shared_render_states = PostEffectRenderStates::singleton();
    if (shared_render_states == nullptr) {
        shared_render_states.reset(new PostEffectRenderStates());
        if (!shared_render_states->initialize(job)) {
            shared_render_states.reset();
        }
    }
    post_effect_render_states = shared_render_states;
    if (post_effect_render_states == nullptr) {
        return fail(nullptr);
    }
    state = std::make_unique<SMAAManager>(has_flag(option_flags, AmbientOcclusionOption::temporal_history));
    if (size->width != state->size.width || size->height != state->size.height) {
        state->reset();
        if (size->width != 0 && size->height != 0) {
            state->requested_size = *size;
            state->requested_mode = SmaaBuildState::wait_renderer_idle;
        }
    }
    if (RenderOptions::instance().ambient_occlusion) {
        programs = std::make_unique<AmbientOcclusionPrograms>();
        if (!programs->create(job, has_flag(option_flags, AmbientOcclusionOption::multisampled))) {
            return fail("Failed to create SSAO helper");
        }
    }
    kernel_texture = acquire_kernel_texture();
    initialized = true;
    return true;
}

namespace {
constexpr std::int32_t POSTFX_INPUT_SLOT = 0x2f;

constexpr std::int32_t POSTFX_SECOND_INPUT_SLOT = 0x30;

constexpr std::int32_t POSTFX_THIRD_INPUT_SLOT = 0x31;

constexpr auto postfx_draw_flags = DynamicVertexFlag::position | DynamicVertexFlag::first_texcoord_two;

constexpr auto light_shaft_draw_flags = DynamicVertexFlag::position;

constexpr std::int32_t MAXIMUM_KERNEL_WIDTH = 16;

constexpr std::size_t MAXIMUM_KERNEL_COUNT = 100;

constexpr float MINIMUM_BLUR_RADIUS = 4.6f;

constexpr float MINIMUM_BLUR_RANGE = 0x1p-22f;

constexpr float KERNEL_CHUNK_RADIUS = 12.0f;

constexpr std::int32_t KERNEL_CHUNK_WIDTH = 13;

constexpr std::array<std::int32_t, 6> KERNEL_CHUNK_WIDTHS = {3, 5, 7, 9, 11, 13};
}

gui::Rect AmbientOcclusionHelper::target_rectangle(FrameBuffer const* frame_buffer) {
    return {.x = 0, .y = 0, .width = frame_buffer->width, .height = frame_buffer->height};
}

void AmbientOcclusionHelper::set_target(RendererContext* context, FrameBuffer* frame_buffer, gui::Rect const& rectangle) {
    RenderTargetClear const clear_buffers{};
    context->set_render_target(frame_buffer, &rectangle, &clear_buffers);
}

namespace {
std::int32_t blur_kernel_widths(float radius, std::array<std::int32_t, MAXIMUM_KERNEL_COUNT>& widths) {
    if (!(radius > MINIMUM_BLUR_RADIUS)) {
        return 0;
    }
    std::size_t position = 0;
    while (true) {
        if (radius <= KERNEL_CHUNK_RADIUS) {
            std::size_t ladder = 0;
            if (radius > 10.0f) {
                ladder = 5;
            } else if (radius > 8.0f) {
                ladder = 4;
            } else if (radius > 6.0f) {
                ladder = 3;
            } else if (radius > 4.0f) {
                ladder = 2;
            } else if (radius > 2.0f) {
                ladder = 1;
            }
            widths[position] = KERNEL_CHUNK_WIDTHS[ladder];
            return static_cast<std::int32_t>(position + 1);
        }
        widths[position] = KERNEL_CHUNK_WIDTH;
        if (position > 0x62) {
            return static_cast<std::int32_t>(position + 1);
        }
        radius = radius + -KERNEL_CHUNK_RADIUS;
        if (!(radius > 0)) {
            return static_cast<std::int32_t>(position + 1);
        }
        ++position;
    }
}
}

void AmbientOcclusionHelper::fill_blur_parameters(std::array<Vector4<float>, 32>& environment, std::size_t count, std::array<float, 16> const& weights,
                                                  std::array<float, 16> const& offsets, float step, bool horizontal) {
    for (std::size_t index = 0; index < count; ++index) {
        auto const offset = step * offsets[index];
        if (horizontal) {
            environment[index] = {.x = offset, .y = 0, .z = weights[index], .w = 0};
        } else {
            environment[index] = {.x = 0, .y = offset, .z = weights[index], .w = 0};
        }
    }
}

FrameBuffer* AmbientOcclusionHelper::blur_frame_buffer(std::int32_t index) {
    return index == 0 ? first_blur_frame_buffer.get() : second_blur_frame_buffer.get();
}

std::shared_ptr<Texture>& AmbientOcclusionHelper::blur_texture(std::int32_t index) {
    return index == 0 ? first_blur_texture : second_blur_texture;
}

Vector2<float> AmbientOcclusionHelper::lower_texture_corner() const {
    auto const y = static_cast<float>(quarter_scale[1]);
    return {.x = 0, .y = !texture_origin_lower_left ? y : 0.0f};
}

Vector2<float> AmbientOcclusionHelper::upper_texture_corner() const {
    auto const y = static_cast<float>(quarter_scale[1]);
    return {.x = static_cast<float>(quarter_scale[0]), .y = !texture_origin_lower_left ? 0.0f : y};
}

void AmbientOcclusionHelper::draw_fullscreen_triangle_with_texture_rectangle(DynamicDraw* draw, gui::Size const* target_size, Vector2<float> const* lower,
                                                                             Vector2<float> const* upper) {
    auto const& flags = RendererStaticFlags::instance();
    auto corners = Vector4<float>{.x = 1.0f, .y = -1.0f, .z = 1.0f, .w = -1.0f};
    if (flags.frame_latency_control_available) {
        auto const horizontal = -1.0f / static_cast<float>(target_size->width);
        auto const vertical = 1.0f / static_cast<float>(target_size->height);
        corners = {.x = vertical + 1.0f, .y = vertical + -1.0f, .z = horizontal + 1.0f, .w = horizontal + -1.0f};
    }
    auto const far_x = corners.z + (corners.z - corners.w);
    auto const far_y = corners.x + (corners.x - corners.y);
    auto const far_u = upper->x + (upper->x - lower->x);
    auto const far_v = upper->y + (upper->y - lower->y);
    auto const third_and_fourth = Vector2<float>{.x = 0.0f, .y = 1.0f};
    draw->begin_primitives(DynamicPrimitiveType::triangles);
    draw->first_texcoord = {lower->x, lower->y, third_and_fourth.x, third_and_fourth.y};
    draw->vertex(corners.w, corners.y, 0.5f);
    draw->first_texcoord = {far_u, lower->y, third_and_fourth.x, third_and_fourth.y};
    draw->vertex(far_x, corners.y, 0.5f);
    draw->first_texcoord = {lower->x, far_v, third_and_fourth.x, third_and_fourth.y};
    draw->vertex(corners.w, far_y, 0.5f);
    draw->end_primitives();
}

std::int32_t AmbientOcclusionHelper::run_blur_passes(RendererContext* context, std::int32_t count, std::int32_t const* kernel_widths, std::int32_t start_index,
                                                     std::shared_ptr<Texture>* input) {
    if (count < 1) {
        return -1;
    }
    auto const input_size = (*input)->size;
    auto const inverse = Vector2<float>{.x = 1.0f / static_cast<float>(input_size.width), .y = 1.0f / static_cast<float>(input_size.height)};
    auto const half_inverse = Vector2<float>{.x = inverse.x * 0.5f, .y = inverse.y * 0.5f};
    auto const negative_half_inverse = Vector2<float>{.x = -half_inverse.x, .y = -half_inverse.y};
    auto& environment = mutable_program_environment_parameters();
    auto* const shaders = &post_effect_render_states->shaders;
    std::int32_t result = -1;
    std::int32_t index = start_index;
    for (std::int32_t position = 0; position < count; ++position) {
        auto const width = kernel_widths[position];
        if (width == 3) {
            auto* const target = blur_frame_buffer(index);
            auto const rectangle = target_rectangle(target);
            set_target(context, target, rectangle);
            set_global_texture(POSTFX_INPUT_SLOT, *input);
            environment[0] = {.x = half_inverse.x, .y = half_inverse.y, .z = negative_half_inverse.x, .w = negative_half_inverse.y};
            auto const draw_flags = postfx_draw_flags;
            auto* const draw = begin_dynamic_draw(context, shaders->blur_3_pixel_2d.get(), &draw_flags);
            auto const size = rectangle.size();
            draw->draw_fullscreen_triangle(size, size, &rectangle);
            end_dynamic_draw(draw);
            release_global_textures(POSTFX_INPUT_SLOT, 1);
            *input = blur_texture(index);
            result = index;
            index = 1 & ~index;
            continue;
        }
        if (width < 5) {
            continue;
        }
        ASSERT(static_cast<std::uint32_t>(width) < static_cast<std::uint32_t>(MAXIMUM_KERNEL_WIDTH));
        auto* const first_target = blur_frame_buffer(index);
        auto const first_rectangle = target_rectangle(first_target);
        set_target(context, first_target, first_rectangle);
        set_global_texture(POSTFX_INPUT_SLOT, *input);
        Shader* shader = nullptr;
        switch (width) {
        case 5:
            shader = shaders->blur_5_pixel_1d.get();
            break;
        case 7:
            shader = shaders->blur_7_pixel_1d.get();
            break;
        case 9:
            shader = shaders->blur_9_pixel_1d.get();
            break;
        case 11:
            shader = shaders->blur_11_pixel_1d.get();
            break;
        case 13:
            shader = shaders->blur_13_pixel_1d.get();
            break;
        default:
            Tools::intern_error("invalid blur kernel width");
        }
        std::array<std::int32_t, 16> row = {};
        std::array<std::int32_t, 16> scratch = {};
        binomial_row(width, row.data(), scratch.data());
        double row_sum = 0;
        for (std::int32_t entry = 0; entry < width; ++entry) {
            row_sum = row_sum + static_cast<double>(row[entry]);
        }
        auto const inverse_sum = static_cast<float>(1.0 / row_sum);
        auto const negative_width = -static_cast<float>(width);
        std::array<float, 16> weights = {};
        std::array<float, 16> offsets = {};
        for (std::int32_t entry = 0; entry < width; ++entry) {
            weights[entry] = static_cast<float>(row[entry]);
            auto const centered = negative_width * 0.5f + static_cast<float>(entry);
            offsets[entry] = centered + 0.5f;
        }
        auto const half = width >> 1;
        std::int32_t merged = 0;
        if (width >= 2) {
            merged = half > 1 ? half : 1;
            for (std::int32_t pair = 0; pair < merged; ++pair) {
                auto const first_weight = weights[2 * pair];
                auto const second_weight = weights[2 * pair + 1];
                auto const first_offset = offsets[2 * pair];
                auto const second_offset = offsets[2 * pair + 1];
                auto const total = first_weight + second_weight;
                weights[pair] = total * inverse_sum;
                offsets[pair] = (first_weight * first_offset + second_weight * second_offset) / total;
            }
        }
        weights[merged] = weights[width - 1] * inverse_sum;
        offsets[merged] = offsets[width - 1];
        ASSERT(merged == half);
        auto const entries = static_cast<std::size_t>(half) + 1;
        fill_blur_parameters(environment, entries, weights, offsets, inverse.x, true);
        auto const draw_flags = postfx_draw_flags;
        auto* const draw = begin_dynamic_draw(context, shader, &draw_flags);
        auto const first_size = first_rectangle.size();
        draw->draw_fullscreen_triangle(first_size, first_size, &first_rectangle);
        *input = blur_texture(index);
        index = index & 1;
        auto const second_index = index ^ 1;
        auto* const second_target = blur_frame_buffer(second_index);
        auto const second_rectangle = target_rectangle(second_target);
        set_target(context, second_target, second_rectangle);
        set_global_texture(POSTFX_INPUT_SLOT, *input);
        fill_blur_parameters(environment, entries, weights, offsets, inverse.y, false);
        auto const second_size = second_rectangle.size();
        draw->draw_fullscreen_triangle(second_size, second_size, &second_rectangle);
        end_dynamic_draw(draw);
        release_global_textures(POSTFX_INPUT_SLOT, 1);
        *input = blur_texture(second_index);
        result = second_index;
    }
    return result;
}

void AmbientOcclusionHelper::render_depth_of_field(RendererContext* context, MainView* view, gui::Rect const* viewport, float near_blur,
                                                   float far_blur) {
    auto const depth_size = view->resolved_linear_depth_texture->size;
    if (depth_size.width < 1 || depth_size.height < 1) {
        return;
    }
    auto const smaller_side = viewport->height < viewport->width ? viewport->height : viewport->width;
    auto const scale = static_cast<float>(smaller_side);
    auto const near_scaled = scale * near_blur;
    auto const far_scaled = scale * far_blur;
    if (near_scaled < MINIMUM_BLUR_RANGE && far_scaled < MINIMUM_BLUR_RANGE) {
        return;
    }
    auto const near_quarter = propagating_maximum(near_scaled * 0.25f, 0.0f);
    auto const far_quarter = propagating_maximum(far_scaled * 0.25f, 0.0f);
    auto const blur_radius = near_quarter < far_quarter ? far_quarter : near_quarter;
    std::array<std::int32_t, MAXIMUM_KERNEL_COUNT> kernel_widths = {};
    auto const kernel_count = blur_kernel_widths(blur_radius, kernel_widths);
    float width_sum = 0;
    for (std::int32_t entry = 0; entry < kernel_count; ++entry) {
        width_sum = width_sum + static_cast<float>(kernel_widths[entry] - 1);
    }
    auto const blur_extent = kernel_count == 0 ? MINIMUM_BLUR_RADIUS : width_sum;
    auto const& ranges = DepthOfFieldParameters::instance();
    auto const near_distance = std::fmax(ranges.near_distance, 0.0f);
    auto const focus_start = ranges.focus_near < near_distance ? near_distance : ranges.focus_near;
    auto const focus_end = ranges.focus_far < ranges.focus_near ? ranges.focus_near : ranges.focus_far;
    auto const far_ratio = far_quarter / blur_extent;
    auto const far_limited = std::fmin(far_ratio, 1.0f);
    auto const far_factor = far_ratio > 0 ? far_limited : 0.0f;
    float near_factor = 0;
    float near_slope = 0;
    float near_bias = 0;
    if (!(near_distance < MINIMUM_BLUR_RANGE)) {
        auto const near_ratio = near_quarter / blur_extent;
        auto const near_limited = std::fmin(near_ratio, 1.0f);
        near_factor = near_ratio > 0 ? near_limited : 0.0f;
        auto const reciprocal = 1.0f / near_distance;
        near_slope = -reciprocal;
        near_bias = near_distance * reciprocal;
    }
    auto const focus_range = focus_end - focus_start;
    float focus_reciprocal = 0;
    float focus_origin = 0;
    float focus_far_factor = 0;
    if (!(focus_range < MINIMUM_BLUR_RANGE)) {
        focus_reciprocal = 1.0f / focus_range;
        focus_origin = focus_reciprocal * -focus_start;
        focus_far_factor = far_factor;
    }
    auto* const states = post_effect_render_states.get();
    auto* const down_frame_buffer = down_sampled_frame_buffer.get();
    auto const down_rectangle = target_rectangle(down_frame_buffer);
    set_target(context, down_frame_buffer, down_rectangle);
    auto& environment = mutable_program_environment_parameters();
    auto const& inverse_scales = this->inverse_scales;
    environment[0] = {.x = inverse_scales[2], .y = inverse_scales[3], .z = 0, .w = 0};
    environment[1] = {.x = 0, .y = inverse_scales[3], .z = 2.0f * inverse_scales[3], .w = 3.0f * inverse_scales[3]};
    environment[2] = {.x = near_slope, .y = near_bias, .z = near_factor, .w = 0};
    set_global_texture(POSTFX_INPUT_SLOT, view->postfx_textures[view->postfx_current_index]);
    auto const draw_flags = postfx_draw_flags;
    auto* const down_draw = begin_dynamic_draw(context, states->shaders.dof_down.get(), &draw_flags);
    auto const lower = lower_texture_corner();
    auto const upper = upper_texture_corner();
    auto const down_size = down_rectangle.size();
    draw_fullscreen_triangle_with_texture_rectangle(down_draw, &down_size, &lower, &upper);
    end_dynamic_draw(down_draw);
    std::shared_ptr<Texture> blurred;
    std::shared_ptr<Texture> source;
    std::int32_t blur_index = -1;
    if (kernel_count != 0) {
        auto blur_input = down_sampled_texture;
        blur_index = run_blur_passes(context, kernel_count, kernel_widths.data(), 0, &blur_input);
    }
    auto* target_frame_buffer = first_blur_frame_buffer.get();
    if (blur_index != -1) {
        blurred = blur_texture(blur_index);
        auto const other = 1 & ~blur_index;
        target_frame_buffer = blur_frame_buffer(other);
        source = blur_texture(other);
    } else {
        blurred = down_sampled_texture;
        source = first_blur_texture;
    }
    auto const target_buffer_rectangle = target_rectangle(target_frame_buffer);
    set_target(context, target_frame_buffer, target_buffer_rectangle);
    auto const near_draw_flags = postfx_draw_flags;
    auto* const near_draw = begin_dynamic_draw(context, states->shaders.dof_near_coc.get(), &near_draw_flags);
    set_global_texture(POSTFX_INPUT_SLOT, down_sampled_texture);
    set_global_texture(POSTFX_SECOND_INPUT_SLOT, blurred);
    auto const target_size = target_buffer_rectangle.size();
    near_draw->draw_fullscreen_triangle(target_size, target_size, &target_buffer_rectangle);
    end_dynamic_draw(near_draw);
    gui::Rect const resolve_rectangle = {.x = 0, .y = 0, .width = target_buffer_rectangle.width, .height = target_buffer_rectangle.height};
    set_target(context, down_frame_buffer, resolve_rectangle);
    auto const half_step_x = 1.0f / static_cast<float>(target_buffer_rectangle.width) * 0.5f;
    auto const half_step_y = 1.0f / static_cast<float>(target_buffer_rectangle.height) * 0.5f;
    environment[0] = {.x = half_step_x, .y = half_step_y, .z = -half_step_x, .w = -half_step_y};
    auto const blur_draw_flags = postfx_draw_flags;
    auto* const blur_draw = begin_dynamic_draw(context, states->shaders.blur_3_pixel_2d.get(), &blur_draw_flags);
    set_global_texture(POSTFX_INPUT_SLOT, source);
    blur_draw->draw_fullscreen_triangle(target_size, target_size, &resolve_rectangle);
    end_dynamic_draw(blur_draw);
    view->bind_second_postfx_target(context, viewport, {});
    auto const final_draw_flags = postfx_draw_flags;
    auto* const final_draw = begin_dynamic_draw(context, states->shaders.dof_final.get(), &final_draw_flags);
    set_global_texture(POSTFX_INPUT_SLOT, view->postfx_textures[view->postfx_current_index]);
    set_global_texture(POSTFX_SECOND_INPUT_SLOT, down_sampled_texture);
    set_global_texture(POSTFX_THIRD_INPUT_SLOT, blurred);
    auto const first_ratio = 2.4f / blur_extent;
    auto const second_ratio = 2.1999998f / blur_extent;
    auto const complement = 1.0f - first_ratio;
    auto const remainder = complement - second_ratio;
    auto const second_limit = remainder < 0 ? complement : second_ratio;
    auto const remainder_clamped = propagating_maximum(remainder, 0.0f);
    environment[0] = {.x = inverse_scales[2], .y = inverse_scales[3], .z = inverse_scales[0], .w = inverse_scales[1]};
    auto const first_slope = -1.0f / first_ratio;
    auto const second_slope = -1.0f / second_limit;
    float reciprocal = 1.0f;
    float tail = 0;
    if (!(remainder_clamped == 0)) {
        auto const negative_reciprocal = -1.0f / remainder_clamped;
        reciprocal = 1.0f / remainder_clamped;
        environment[1] = {.x = first_slope, .y = second_slope, .z = negative_reciprocal, .w = reciprocal};
        auto const shifted = remainder_clamped + -1.0f;
        tail = shifted / remainder_clamped;
    } else {
        environment[1] = {.x = first_slope, .y = second_slope, .z = 0, .w = 0};
    }
    auto const remaining = 1.0f - remainder_clamped;
    environment[2] = {.x = 1.0f, .y = remaining / second_limit, .z = reciprocal, .w = tail};
    environment[3] = {.x = focus_reciprocal, .y = focus_origin, .z = focus_far_factor, .w = 0};
    final_draw->draw_fullscreen_triangle(viewport->size(), {.width = depth_size.width, .height = depth_size.height}, viewport);
    end_dynamic_draw(final_draw);
    release_global_textures(POSTFX_INPUT_SLOT, 3);
    std::swap(view->postfx_current_index, view->postfx_next_index);
}

void AmbientOcclusionHelper::render_bloom(RendererContext* context, MainView* view, gui::Rect const* viewport, bool bloom,
                                          bool light_shafts) {
    auto* const scene = view->scene_color_texture.get();
    auto const scene_multisampled = is_multisample(scene->msaa);
    auto const scene_width = scene->size.width;
    auto const scene_height = scene->size.height;
    auto* const down_frame_buffer = down_sampled_frame_buffer.get();
    auto const down_rectangle = target_rectangle(down_frame_buffer);
    set_target(context, down_frame_buffer, down_rectangle);
    auto const scene_width_float = static_cast<float>(scene_width);
    auto const inverse_width = 1.0f / scene_width_float;
    auto const scene_height_float = static_cast<float>(scene_height);
    auto const inverse_height = 1.0f / scene_height_float;
    auto& environment = mutable_program_environment_parameters();
    environment[0] = {.x = inverse_width, .y = inverse_height, .z = scene_width_float, .w = scene_height_float};
    environment[1] = {.x = exposure_value(), .y = 1.5f, .z = 10.0f, .w = 0};
    set_global_texture(POSTFX_INPUT_SLOT, view->scene_color_texture);
    auto* const states = post_effect_render_states.get();
    auto const& down_shader = scene_multisampled ? states->shaders.bloom_down_msaa_input : states->shaders.bloom_down;
    auto const down_flags = postfx_draw_flags;
    auto* const down_draw = begin_dynamic_draw(context, down_shader.get(), &down_flags);
    auto const lower = lower_texture_corner();
    auto const upper = upper_texture_corner();
    auto const down_size = down_rectangle.size();
    draw_fullscreen_triangle_with_texture_rectangle(down_draw, &down_size, &lower, &upper);
    end_dynamic_draw(down_draw);
    release_global_textures(POSTFX_INPUT_SLOT, 1);
    auto const amount_raw = bloom_amount();
    auto const amount_limited = std::fmin(amount_raw, 1.0f);
    auto const amount = amount_raw > 0 ? amount_limited : 0.0f;
    auto const inverse_amount = 1.0f - amount;
    auto const far_weight = amount * 0.06f;
    auto const blend = inverse_amount * 0.03f + far_weight;
    auto const smaller_side = scene_height < scene_width ? scene_height : scene_width;
    auto const radius = blend * static_cast<float>(smaller_side);
    std::array<std::int32_t, MAXIMUM_KERNEL_COUNT> kernel_widths = {};
    auto const kernel_count = blur_kernel_widths(radius, kernel_widths);
    std::shared_ptr<Texture> blurred;
    std::int32_t blur_index = -1;
    if (kernel_count != 0) {
        auto blur_input = down_sampled_texture;
        blur_index = run_blur_passes(context, kernel_count, kernel_widths.data(), 0, &blur_input);
    }
    if (blur_index != -1) {
        blurred = blur_texture(blur_index);
    } else {
        blurred = down_sampled_texture;
    }
    ASSERT(scene_width == view->size.width && scene_height == view->size.height);
    view->bind_postfx_target(context, viewport, {});
    auto const viewport_extent = viewport->size();
    if (bloom) {
        auto const final_flags = postfx_draw_flags;
        auto* const final_draw = begin_dynamic_draw(context, states->shaders.bloom_final.get(), &final_flags);
        set_global_texture(POSTFX_INPUT_SLOT, blurred);
        auto const intensity = RenderOptions::instance().bloom_intensity * 0.08f;
        environment[0] = {.x = 0, .y = intensity, .z = 0, .w = 0};
        auto const viewport_x = viewport->x;
        auto const viewport_y = viewport->y;
        auto const viewport_right = viewport->width + viewport_x;
        auto const origin_lower_left = texture_origin_lower_left;
        auto const horizontal = 1.0 / (quarter_scale[0] * static_cast<double>(scene_width));
        Vector2<float> texture_lower = {};
        Vector2<float> texture_upper = {};
        texture_lower.x = static_cast<float>(horizontal * static_cast<double>(viewport_x));
        texture_upper.x = static_cast<float>(horizontal * static_cast<double>(viewport_right));
        auto const vertical = 1.0 / (quarter_scale[1] * static_cast<double>(scene_height));
        std::int32_t lower_source = viewport_y;
        std::int32_t upper_source = viewport->height + viewport_y;
        if (!origin_lower_left) {
            lower_source = scene_height - viewport_y;
            upper_source = scene_height - (viewport_y + viewport->height);
        }
        texture_lower.y = static_cast<float>(vertical * static_cast<double>(lower_source));
        texture_upper.y = static_cast<float>(vertical * static_cast<double>(upper_source));
        draw_fullscreen_triangle_with_texture_rectangle(final_draw, &viewport_extent, &texture_lower, &texture_upper);
        end_dynamic_draw(final_draw);
        release_global_textures(POSTFX_INPUT_SLOT, 1);
    }
    if (light_shafts) {
        auto const shaft_flags = light_shaft_draw_flags;
        auto* const shaft_draw = begin_dynamic_draw(context, states->shaders.light_shafts.get(), &shaft_flags);
        set_global_texture(POSTFX_INPUT_SLOT, blurred);
        set_global_texture(POSTFX_SECOND_INPUT_SLOT, states->shaders.light_shafts_texture);
        environment[0] = {.x = inverse_width, .y = inverse_height, .z = scene_width_float, .w = scene_height_float};
        shaft_draw->draw_fullscreen_depth_triangle(viewport_extent);
        end_dynamic_draw(shaft_draw);
        release_global_textures(POSTFX_INPUT_SLOT, 1);
    }
}

void AmbientOcclusionHelper::render_color_grading(RendererContext* context, MainView* view, gui::Rect const* viewport,
                                                  PostEffectFlags const* flags, ChromaticAberration const* chromatic_aberration,
                                                  Vector4<float> const* secondary_tangents) {
    auto const screen_height = view->size.height;
    auto const screen_width = view->size.width;
    auto const& input = view->postfx_textures[view->postfx_current_index];
    auto const input_size = input->size;
    ASSERT(input_size.width == screen_width && input_size.height == screen_height);
    view->bind_second_postfx_target(context, viewport, {});
    auto const viewport_width = viewport->width;
    auto const viewport_height = viewport->height;
    auto const draw_flags = postfx_draw_flags;
    auto* const draw = begin_dynamic_draw(context, post_effect_render_states->shaders.final.get(), &draw_flags);
    set_global_texture(POSTFX_INPUT_SLOT, input);
    set_global_texture(POSTFX_SECOND_INPUT_SLOT, kernel_texture);
    Matrix4x3rm<float> accumulated = {};
    accumulated.rows = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}};
    bool has_transform = false;
    auto const effects = flags->effects;
    float chromatic_gain = 1.0f;
    float horizontal_scale = 1.0f;
    float vertical_scale = 1.0f;
    float center_x = 0.5f;
    float center_y = 0.5f;
    float edge_x = 1.0f;
    float edge_y = 1.0f;
    float chromatic_enabled = 0;
    Vector2<float> vignette_offset = {.x = 0, .y = 0};
    float vignette_x = 0;
    float vignette_y = 0;
    if ((effects & 0x1) != 0) {
        auto const strength = chromatic_aberration->strength;
        if (viewport_width == screen_width && viewport_height == input_size.height) {
            chromatic_gain = strength + 1.0f;
            edge_x = 1.0f - strength;
            edge_y = edge_x;
            chromatic_enabled = 1.0f;
        } else {
            float ratio_x = 1.0f;
            float strength_y = strength;
            if (viewport_width != screen_width) {
                ratio_x = static_cast<float>(viewport_width) / static_cast<float>(screen_width);
                auto const half_width = viewport_width / 2;
                center_x = static_cast<float>(viewport->x + half_width) / static_cast<float>(screen_width);
            }
            if (viewport_height != input_size.height) {
                auto const ratio_y = static_cast<float>(viewport_height) / static_cast<float>(input_size.height);
                auto const half_height = viewport_height / 2;
                std::int32_t anchor = 0;
                if (texture_origin_lower_left) {
                    anchor = half_height + viewport->y;
                } else {
                    anchor = (input_size.height - viewport->y) + -half_height;
                }
                center_y = static_cast<float>(anchor) / static_cast<float>(input_size.height);
                strength_y = strength * ratio_y;
            }
            auto const strength_x = strength * ratio_x;
            horizontal_scale = 1.0f - strength_x;
            vertical_scale = 1.0f - strength_y;
            edge_x = strength_x * -2.0f + 1.0f;
            edge_y = strength_y * -2.0f + 1.0f;
            chromatic_enabled = 1.0f;
        }
    }
    float vignette_strength_negated = 0;
    if ((effects & 0x100) != 0) {
        vignette_strength_negated = -vignette_strength;
        auto const radius = vignette_radius();
        auto const doubled = radius + radius;
        vignette_x = 1.0f;
        if (!(doubled > 0)) {
            vignette_y = 1.0f;
        } else {
            auto const sum_vertical = secondary_tangents->z + secondary_tangents->w;
            auto const sum_horizontal = secondary_tangents->y + secondary_tangents->x;
            vignette_x = sum_horizontal / doubled;
            vignette_y = sum_vertical / doubled;
            auto const second = RendererStaticFlags::instance().texture_origin_upper_left ? secondary_tangents->z : secondary_tangents->w;
            vignette_offset = {.x = (radius - secondary_tangents->x) / doubled, .y = (radius - second) / doubled};
        }
    }
    if ((effects & 0x80) != 0) {
        auto const& balance = color_balance();
        if (!(balance.x == 1.0f && balance.y == 1.0f && balance.z == 1.0f)) {
            accumulated.rows = {{{balance.x, 0.0f, 0.0f, 0.0f}, {0.0f, balance.y, 0.0f, 0.0f}, {0.0f, 0.0f, balance.z, 0.0f}}};
            has_transform = true;
        }
    }
    auto combine = [&](Matrix4x3rm<float> const& transform) {
        accumulated = has_transform ? transform * accumulated : transform;
        has_transform = true;
    };
    if ((effects & 0x40) != 0 && !(contrast == 0.0f)) {
        auto const middle = srgb_to_linear(0.5f);
        Matrix4x3rm<float> transform = {};
        transform.rows = {{{1.0f, 0.0f, 0.0f, -middle}, {0.0f, 1.0f, 0.0f, -middle}, {0.0f, 0.0f, 1.0f, -middle}}};
        auto const gain = contrast + 1.0f;
        transform.scale_globally(gain, gain, gain);
        for (auto& row : transform.rows) {
            row[3] = middle + row[3];
        }
        combine(transform);
    }
    if ((effects & 0x20) != 0 && !(brightness() == 1.0f)) {
        auto const value = brightness();
        Matrix4x3rm<float> transform = {};
        transform.rows = {{{value, 0.0f, 0.0f, 0.0f}, {0.0f, value, 0.0f, 0.0f}, {0.0f, 0.0f, value, 0.0f}}};
        combine(transform);
    }
    if ((effects & 0x10) != 0 && !(desaturation == 0.0f)) {
        auto const amount = desaturation;
        auto const complement = 1.0f - amount;
        auto const red_weight = amount * 0.299f;
        auto const green_weight = amount * 0.587f;
        auto const blue_weight = amount * 0.114f;
        auto const zero = 0.0f;
        auto const red_to_green = complement * zero + green_weight;
        auto const red_to_blue = complement * zero + blue_weight;
        auto const green_to_red = complement * zero + red_weight;
        Matrix4x3rm<float> transform = {};
        transform.rows = {{{complement + red_weight, red_to_green, red_to_blue, 0.0f},
                           {green_to_red, complement + green_weight, red_to_blue, 0.0f},
                           {green_to_red, red_to_green, complement + blue_weight, 0.0f}}};
        combine(transform);
    }
    auto& environment = mutable_program_environment_parameters();
    environment[0] = {.x = chromatic_gain, .y = chromatic_gain, .z = edge_x, .w = edge_y};
    environment[1] = {.x = horizontal_scale, .y = vertical_scale, .z = center_x, .w = center_y};
    environment[2] = {.x = vignette_x, .y = vignette_y, .z = vignette_offset.x, .w = vignette_offset.y};
    environment[3] = {.x = has_transform ? 1.0f : 0.0f, .y = vignette_strength_negated, .z = 1.0f, .w = chromatic_enabled};
    for (std::size_t row = 0; row < accumulated.rows.size(); ++row) {
        auto const& values = accumulated.rows[row];
        environment[4 + row] = {.x = values[0], .y = values[1], .z = values[2], .w = values[3]};
    }
    draw->draw_fullscreen_triangle(viewport->size(), {.width = input_size.width, .height = input_size.height}, viewport);
    end_dynamic_draw(draw);
    release_global_textures(POSTFX_INPUT_SLOT, 2);
    std::swap(view->postfx_current_index, view->postfx_next_index);
}

namespace {
constexpr std::uint16_t post_effect_presented_view_flag = 0x10;

constexpr std::uint16_t SHARPNESS_POST_EFFECT = 0x200;

constexpr float MINIMUM_DEPTH_OF_FIELD_BLUR = 0x1p-21f;

constexpr std::int32_t AMBIENT_OCCLUSION_DEPTH_SLOT = 0x2f;

constexpr std::int32_t AMBIENT_OCCLUSION_ROTATION_SLOT = 0x30;

constexpr std::int32_t AMBIENT_OCCLUSION_NORMAL_SLOT = 0x31;

constexpr auto ambient_occlusion_draw_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::first_texcoord_two;

constexpr std::size_t PROJECTION_PARAMETER_OFFSET = 1;
}

void AmbientOcclusionHelper::render_ambient_occlusion(RendererContext* context, MainView* view, ViewState* view_state, bool first_pass) {
    auto* const state = this->state.get();
    auto* const programs = this->programs.get();
    if (programs == nullptr || state == nullptr) {
        return;
    }
    if (state->has_edge_textures == 0 || state->has_render_buffers == 0) {
        return;
    }
    bool const multisampled_view = 1 <= view->msaa && view->msaa <= 0xfe;
    if (multisampled_view != programs->multisampled) {
        log_leveled(LogLevel::warning, "%s\n", "Internal error: SSAO not compatible with current MSAA mode");
    }
    auto const size = view->size;
    auto const* const viewport = &view_state->viewport;
    RenderTargetClear const clear_buffers{};
    context->set_render_target(state->edge_frame_buffers[1].get(), viewport, &clear_buffers);
    auto const draw_flags = ambient_occlusion_draw_flags;
    auto* const occlusion_draw = begin_dynamic_draw(context, programs->ssao_shader.get(), &draw_flags);
    set_global_texture(AMBIENT_OCCLUSION_DEPTH_SLOT, view->resolved_linear_depth_texture);
    set_global_texture(AMBIENT_OCCLUSION_ROTATION_SLOT, programs->rotation_disc_texture);
    set_global_texture(AMBIENT_OCCLUSION_NORMAL_SLOT, view->normal_texture);
    auto& parameters = mutable_program_environment_parameters();
    parameters[0] = {.x = static_cast<float>(size.width), .y = static_cast<float>(size.height), .z = 0, .w = 0};
    Matrix4x4<float> bias;
    texture_bias_matrix(bias, 0.0f, size.width, size.height);
    multiply_matrix4x4_dispatched(bias, view_state->projection, bias);
    auto const& columns = bias.columns;
    parameters[PROJECTION_PARAMETER_OFFSET] = {.x = columns[0].x, .y = columns[1].x, .z = columns[2].x, .w = columns[3].x};
    parameters[PROJECTION_PARAMETER_OFFSET + 1] = {.x = columns[0].y, .y = columns[1].y, .z = columns[2].y, .w = columns[3].y};
    parameters[PROJECTION_PARAMETER_OFFSET + 2] = {.x = columns[0].z, .y = columns[1].z, .z = columns[2].z, .w = columns[3].z};
    parameters[PROJECTION_PARAMETER_OFFSET + 3] = {.x = columns[0].w, .y = columns[1].w, .z = columns[2].w, .w = columns[3].w};
    Vector2<float> const sample_offset = first_pass ? view_state->sample_offset : Vector2<float>{.x = 0, .y = 0};
    compute_viewport_unprojection(RendererStaticFlags::instance().texture_origin_upper_left, viewport,
                                  &size, has_flag(view_state->flags, ViewStateFlag::orthographic) ? &view_state->projection : nullptr,
                                  &view_state->tangents, &sample_offset.x,
                                  std::span(parameters).subspan<5, 3>());
    auto const flipped = size.height - viewport->y - viewport->height;
    auto const lower = RendererStaticFlags::instance().texture_origin_upper_left ? flipped : viewport->y;
    auto const width = static_cast<float>(size.width);
    auto const height = static_cast<float>(size.height);
    parameters[8] = {.x = static_cast<float>(viewport->width) / width,
                                            .y = static_cast<float>(viewport->height) / height,
                                            .z = static_cast<float>(viewport->x) / width,
                                            .w = static_cast<float>(lower) / height};
    auto const& kernel = ambient_occlusion_kernel;
    for (std::size_t index = 0; index < kernel.size(); ++index) {
        parameters[9 + index] = {.x = kernel[index][0], .y = kernel[index][1], .z = kernel[index][2], .w = kernel[index][3]};
    }
    occlusion_draw->draw_fullscreen_triangle(viewport->size(), size, viewport);
    end_dynamic_draw(occlusion_draw);
    release_global_textures(AMBIENT_OCCLUSION_DEPTH_SLOT, 3);
    context->set_render_target(state->edge_frame_buffers[0].get(), viewport, &clear_buffers);
    auto* const blur_draw = begin_dynamic_draw(context, programs->blur_shader.get(), &draw_flags);
    set_global_texture(AMBIENT_OCCLUSION_DEPTH_SLOT, view->resolved_linear_depth_texture);
    set_global_texture(AMBIENT_OCCLUSION_ROTATION_SLOT, state->edge_textures[1]);
    parameters[0] = {.x = static_cast<float>(1.0 / static_cast<double>(size.width)),
                     .y = static_cast<float>(1.0 / static_cast<double>(size.height)),
                     .z = 0,
                     .w = 0};
    blur_draw->draw_fullscreen_triangle(viewport->size(), size, viewport);
    end_dynamic_draw(blur_draw);
    release_global_textures(AMBIENT_OCCLUSION_DEPTH_SLOT, 2);
}

void AmbientOcclusionHelper::render_post_effects(RendererContext* context, MainView* view, ViewState* view_state, PostEffectFlags const* flags,
                                                 ChromaticAberration const* chromatic_aberration) {
    if (!initialized) {
        log_leveled(LogLevel::error, "%s\n", "err0");
        return;
    }
    if ((view->flags & post_effect_presented_view_flag) != 0) {
        return;
    }
    if (view_state->viewport.width < 1 || view_state->viewport.height < 1) {
        return;
    }
    auto const& depth_of_field_settings = DepthOfFieldParameters::instance();
    auto const near_blur = depth_of_field_settings.blur_radius;
    auto const far_blur = depth_of_field_settings.blur_falloff;
    std::uint16_t const effects = flags->effects;
    bool depth_of_field = false;
    if ((effects & 0x4) != 0 && view->resolved_linear_depth_texture != nullptr) {
        depth_of_field = near_blur >= MINIMUM_DEPTH_OF_FIELD_BLUR || far_blur >= MINIMUM_DEPTH_OF_FIELD_BLUR;
    }
    bool bloom = false;
    if ((effects & 0x2) != 0 && engine::RenderOptions::instance().bloom && RenderOptions::instance().bloom_intensity > 0.0f) {
        auto* const states = post_effect_render_states.get();
        auto const& down = 1 <= view->msaa && view->msaa <= 0xfe ? states->shaders.bloom_down_msaa_input : states->shaders.bloom_down;
        if (down != nullptr) {
            bloom = states->shaders.bloom_final != nullptr;
        }
    }
    bool light_shafts = false;
    if ((effects & 0x8) != 0) {
        auto* const states = post_effect_render_states.get();
        auto const& down = 1 <= view->msaa && view->msaa <= 0xfe ? states->shaders.bloom_down_msaa_input : states->shaders.bloom_down;
        if (down != nullptr && states->shaders.light_shafts_texture != nullptr) {
            light_shafts = states->shaders.light_shafts != nullptr;
        }
    }
    bool color_grading = false;
    if ((effects & 0x1) != 0 && chromatic_aberration->strength > 0.0f) {
        color_grading = true;
    } else {
        color_grading = (effects & 0x1f0) != 0;
    }
    bool const antialiasing = state != nullptr && (effects & 0x400) != 0;
    if (!depth_of_field && !bloom && !color_grading && (effects & SHARPNESS_POST_EFFECT) == 0 && !antialiasing) {
        return;
    }
    auto const* const viewport = &view_state->viewport;
    if (depth_of_field) {
        render_depth_of_field(context, view, viewport, near_blur, far_blur);
    }
    if (bloom || light_shafts) {
        render_bloom(context, view, viewport, bloom, light_shafts);
    }
    if (antialiasing) {
        render_antialiasing(context, view, view_state, flags->blend_weight_shader_type);
    }
    if ((effects & SHARPNESS_POST_EFFECT) != 0) {
        render_sharpness(context, view, viewport, sharpness);
    }
    if (color_grading) {
        render_color_grading(context, view, viewport, flags, chromatic_aberration, &view_state->secondary_tangents);
    }
}

bool AmbientOcclusionHelper::ambient_occlusion_ready() {
    if (programs == nullptr || state == nullptr) {
        return false;
    }
    return state->has_edge_textures != 0 && state->has_render_buffers != 0;
}

void AmbientOcclusionHelper::render_antialiasing(RendererContext* context, MainView* view, ViewState* view_state, std::uint8_t blend_weight_shader_type) {
    auto* const state = this->state.get();
    if (state == nullptr || state->requested_mode != engine::SmaaBuildState::ready) {
        return;
    }
    auto const* const viewport = &view_state->viewport;
    state->edge_textures[1]->unbind_from_texture_units(context);
    std::array<std::int32_t, 2> const origin = {};
    std::array<std::int32_t, 2> const destination = {};
    std::array<std::int32_t, 2> const extent = {view->size.width, view->size.height};
    context->blit(view->postfx_frame_buffers[view->postfx_current_index].get(), state->edge_frame_buffers[1].get(), &origin, &extent, &destination);
    state->edge_detection_pass(context, viewport);
    state->blending_weight_pass(context, viewport, blend_weight_shader_type);
    context->insert_marker("SMAA NeighborhoodBlendingPostFXBuf");
    view->bind_second_postfx_target(context, viewport, {});
    auto const draw_flags = postfx_draw_flags;
    auto* const draw = begin_dynamic_draw(context, state->programs[NEIGHBORHOOD_BLENDING_PROGRAM_INDEX].get(), &draw_flags);
    set_global_texture(POSTFX_INPUT_SLOT, view->postfx_textures[view->postfx_current_index]);
    set_global_texture(POSTFX_SECOND_INPUT_SLOT, state->edge_textures[1]);
    draw->draw_fullscreen_triangle(viewport->size(), state->size, viewport);
    end_dynamic_draw(draw);
    std::swap(view->postfx_current_index, view->postfx_next_index);
    release_global_textures(POSTFX_INPUT_SLOT, 2);
}

void AmbientOcclusionHelper::render_sharpness(RendererContext* context, MainView* view, gui::Rect const* viewport, float sharpness) {
    if (!(sharpness > 0)) {
        return;
    }
    auto const& source = view->postfx_textures[view->postfx_current_index];
    auto const source_size = source->size;
    view->bind_second_postfx_target(context, viewport, {});
    auto const draw_flags = postfx_draw_flags;
    auto* const draw = begin_dynamic_draw(context, post_effect_render_states->shaders.sharpness.get(), &draw_flags);
    set_global_texture(POSTFX_INPUT_SLOT, source);
    auto* const parameters = mutable_program_environment_parameters().data();
    auto const negative = -sharpness;
    parameters[0] = {.x = 1.0f / static_cast<float>(source_size.width), .y = 1.0f / static_cast<float>(source_size.height), .z = 0, .w = 0};
    parameters[1] = {.x = negative, .y = negative, .z = negative, .w = 0};
    auto const scaled = sharpness * 8.0f;
    auto const center = scaled + 1.0f;
    parameters[2] = {.x = negative, .y = center, .z = negative, .w = 0};
    parameters[3] = {.x = negative, .y = negative, .z = negative, .w = 0};
    draw->draw_fullscreen_triangle(viewport->size(), {.width = source_size.width, .height = source_size.height}, viewport);
    end_dynamic_draw(draw);
    release_global_textures(POSTFX_INPUT_SLOT, 1);
    std::swap(view->postfx_current_index, view->postfx_next_index);
}
}
