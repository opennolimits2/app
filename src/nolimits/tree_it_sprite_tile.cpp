#include "nolimits/tree_tool.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/bitmap.hpp"
#include "engine/collada_timer.hpp"
#include "engine/color.hpp"
#include "engine/engine.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/game_object.hpp"
#include "engine/graph_tools.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/main_view.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/pixel_format.hpp"
#include "engine/projection.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/pseudo_number_generator_mt19937.hpp"
#include "engine/ray.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/render_layer_filter.hpp"
#include "engine/scene_query.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/texture.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t ALL_LAYERS = 0xffffffff;
constexpr std::uint32_t NO_LAYERS = 0;
constexpr auto NEAR_PLANE = 0.5f;
constexpr auto MINIMUM_NORMAL_LENGTH = 0x1p-22f;
constexpr auto BYTE_MAXIMUM = 255.0f;
constexpr auto PACKED_NORMAL_DIVISOR = 1023.0f;
constexpr std::uint32_t half_exponent_mask = 0x7c00;
constexpr std::uint32_t HALF_MAGNITUDE_MASK = 0x0fffe000;
constexpr std::uint32_t TEN_BIT_MASK = 0x3ff;


struct NormalImage {
    std::vector<engine::Vector4<float>> pixels;
    engine::gui::Size size;

    void downscale(engine::gui::Size target_size);
    void dither_alpha();
    void pack(engine::Bitmap* bitmap) const;

private:
    static std::uint8_t color_channel(float value);
};

struct SpriteCapture {
    engine::JobState* job;
    engine::RendererContext* context;
    engine::MainView* g_buffer;
    engine::GameObject* game_object;
    engine::ViewState* view_state;
    engine::ViewportRectangle const* rectangle;
    engine::gui::Size size;
    std::array<engine::IntrusivePointer<engine::Bitmap>, 2>* bitmaps;
    NormalImage* image;
    std::vector<float>* depths;

    bool read_depth_pixels();
    bool read_normal_pixels(engine::PixelFormat format);
    bool capture_views();
};

struct OcclusionTracer {
    std::int32_t width;
    std::int32_t height;
    engine::Bitmap* bitmap;
    engine::GameObject* game_object;
    std::vector<float> const* depths;
    engine::ViewState const* view_state;
    engine::Matrix4x4<float> const* inverse_view_projection;
    std::int32_t ray_count;
    float scale;
    float threshold;
    engine::Vector3<float> view_direction;

    void darken_row(std::int32_t row) const;

private:
    float device_depth(float depth) const;
    engine::Vector3<float> unprojected(engine::Vector4<float> const& device) const;
    float occluded_fraction(engine::Vector4<float> device, float depth) const;
};

std::int32_t rounded_channel(float value) {
    return static_cast<std::int32_t>(value + (!(value >= 0.0f) ? -0.49999988f : 0.5f));
}

float normal_component(float value, float divisor) {
    return value / divisor * 2.0f - 1.0f;
}

float half_to_float(std::uint16_t half) {
    auto const value = static_cast<std::uint32_t>(half);
    auto const magnitude = ((value << 13) & HALF_MAGNITUDE_MASK) + 0x38000000;
    auto const kept = (value & half_exponent_mask) == 0 ? 0u : magnitude;
    return std::copysign(std::bit_cast<float>(kept), static_cast<std::int16_t>(half) < 0 ? -1.0f : 1.0f);
}

template <typename Value>
Value load_value(std::byte const* source) {
    Value value;
    std::memcpy(&value, source, sizeof(Value));
    return value;
}

void convert_rgba8_normals(std::vector<std::byte> const& raw, std::vector<engine::Vector4<float>>& pixels) {
    auto const* source = raw.data();
    for (auto& pixel : pixels) {
        auto const red = static_cast<float>(load_value<std::uint8_t>(source));
        pixel.x = normal_component(red, BYTE_MAXIMUM);
        auto const green = static_cast<float>(load_value<std::uint8_t>(source + 1));
        pixel.y = normal_component(green, BYTE_MAXIMUM);
        auto const blue = static_cast<float>(load_value<std::uint8_t>(source + 2));
        pixel.z = normal_component(blue, BYTE_MAXIMUM);
        auto const alpha = static_cast<float>(load_value<std::uint8_t>(source + 3));
        pixel.w = alpha / BYTE_MAXIMUM;
        source += 4;
    }
}

void convert_rgb10a2_normals(std::vector<std::byte> const& raw, std::vector<engine::Vector4<float>>& pixels) {
    auto const* source = raw.data();
    for (auto& pixel : pixels) {
        auto const packed = load_value<std::uint32_t>(source);
        auto const red = static_cast<float>(packed & TEN_BIT_MASK);
        pixel.x = normal_component(red, PACKED_NORMAL_DIVISOR);
        auto const green = static_cast<float>((packed >> 10) & TEN_BIT_MASK);
        pixel.y = normal_component(green, PACKED_NORMAL_DIVISOR);
        auto const blue = static_cast<float>((packed >> 20) & TEN_BIT_MASK);
        pixel.z = normal_component(blue, PACKED_NORMAL_DIVISOR);
        auto const alpha = static_cast<float>(packed >> 30);
        pixel.w = alpha / 3.0f;
        source += 4;
    }
}

void convert_rgba16_float_normals(std::vector<std::byte> const& raw, std::vector<engine::Vector4<float>>& pixels) {
    auto const* source = raw.data();
    for (auto& pixel : pixels) {
        pixel.x = half_to_float(load_value<std::uint16_t>(source));
        pixel.y = half_to_float(load_value<std::uint16_t>(source + 2));
        pixel.z = half_to_float(load_value<std::uint16_t>(source + 4));
        pixel.w = half_to_float(load_value<std::uint16_t>(source + 6));
        source += 8;
    }
}

bool normalize_normals(std::vector<engine::Vector4<float>>& pixels, bool fix_simple_lighting, float strength) {
    auto fixed = false;
    for (auto& pixel : pixels) {
        auto x = pixel.x;
        auto y = pixel.y;
        auto z = pixel.z;
        auto length_squared = y * y;
        length_squared = x * x + length_squared;
        length_squared = z * z + length_squared;
        auto length = std::sqrt(length_squared);
        if (!(length < MINIMUM_NORMAL_LENGTH)) {
            auto const inverse = 1.0f / length;
            x = x * inverse;
            y = y * inverse;
            pixel.x = x;
            pixel.y = y;
            z = z * inverse;
            pixel.z = z;
        } else {
            pixel.x = 0.0f;
            pixel.y = 0.0f;
            x = 0.0f;
            y = 0.0f;
            z = 0.0f;
            length = 0.0f;
            pixel.z = z;
        }
        if (!fix_simple_lighting || !(static_cast<double>(length) < 0.7)) {
            continue;
        }
        fixed = true;
        auto const kept = 1.0f - strength;
        x = x * kept;
        y = y * kept;
        z = z * kept;
        x = x + 0.0f;
        y = y + strength;
        z = z + 0.0f;
        auto jittered_squared = y * y;
        jittered_squared = x * x + jittered_squared;
        jittered_squared = z * z + jittered_squared;
        auto const jittered_length = std::sqrt(jittered_squared);
        if (!(jittered_length < MINIMUM_NORMAL_LENGTH)) {
            auto const inverse = 1.0f / jittered_length;
            pixel.x = x * inverse;
            pixel.y = y * inverse;
            pixel.z = z * inverse;
        } else {
            pixel.x = 0.0f;
            pixel.y = 0.0f;
            pixel.z = 0.0f;
        }
    }
    return fixed;
}

void combine_captures(engine::Bitmap* color_bitmap, engine::Bitmap* reference_bitmap, NormalImage& image, float ambient_scale, float ambient_bias) {
    auto const scales_by_ambient = ambient_bias != 1.0f || ambient_scale != 0.0f;
    auto const width = color_bitmap->size.width;
    auto const height = color_bitmap->size.height;
    if (height < 1 || width < 1) {
        return;
    }
    for (std::int64_t row = 0; row != static_cast<std::int64_t>(static_cast<std::uint32_t>(height)); ++row) {
        for (std::int64_t column = 0; column != static_cast<std::int64_t>(static_cast<std::uint32_t>(width)); ++column) {
            auto const index = row * static_cast<std::int64_t>(color_bitmap->size.width) + column;
            auto const pixel = color_bitmap->pixels[index];
            auto const reference_index = row * static_cast<std::int64_t>(reference_bitmap->size.width) + column;
            auto const reference = reference_bitmap->pixels[reference_index];
            auto const normal_index = row * static_cast<std::int64_t>(image.size.width) + column;
            if ((pixel & 0xff) == (reference & 0xff)) {
                engine::PackedColor color{.channels = pixel};
                if (scales_by_ambient) {
                    auto const alpha = static_cast<float>(pixel >> 24) / BYTE_MAXIMUM;
                    auto const raw_factor = alpha * ambient_scale + ambient_bias;
                    auto const factor = raw_factor > 0.0f ? std::fmin(raw_factor, 1.0f) : 0.0f;
                    if (factor != 1.0f) {
                        engine::Vector3<float> fractions;
                        color.linear_rgb_fractions(fractions);
                        fractions.x = fractions.x * factor;
                        fractions.y = fractions.y * factor;
                        fractions.z = factor * fractions.z;
                        color.set_from_linear_rgb(fractions);
                    }
                }
                color_bitmap->pixels[index] = color.channels | 0xff000000;
                image.pixels[static_cast<std::size_t>(normal_index)].w = 1.0f;
                continue;
            }
            color_bitmap->pixels[index] = 0;
            image.pixels[static_cast<std::size_t>(normal_index)] = {.x = 0.0f, .y = 0.0f, .z = 1.0f, .w = 0.0f};
        }
    }
}

void NormalImage::downscale(engine::gui::Size target_size) {
    ASSERT(target_size.width != 0 && target_size.height != 0);
    ASSERT(size.width >= target_size.width && size.height >= target_size.height);
    auto const horizontal_factor = size.width / target_size.width;
    ASSERT(size.width - horizontal_factor * target_size.width == 0);
    auto const vertical_factor = size.height / target_size.height;
    ASSERT(size.height - vertical_factor * target_size.height == 0);
    NormalImage scaled;
    scaled.size = target_size;
    scaled.pixels.resize(static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(
        static_cast<std::uint32_t>(target_size.width) * static_cast<std::uint32_t>(target_size.height)))));
    if (target_size.height >= 1 && target_size.width >= 1) {
        if (vertical_factor <= 0 || horizontal_factor <= 0) {
            for (std::int32_t row = 0; row != target_size.height; ++row) {
                for (std::int32_t column = 0; column != target_size.width; ++column) {
                    scaled.pixels[static_cast<std::size_t>(static_cast<std::int64_t>(row) * target_size.width + column)] = {};
                }
            }
        } else {
            auto const block_area = static_cast<float>(vertical_factor * horizontal_factor);
            for (std::int32_t row = 0; row != target_size.height; ++row) {
                for (std::int32_t column = 0; column != target_size.width; ++column) {
                    auto& target = scaled.pixels[static_cast<std::size_t>(static_cast<std::int64_t>(row) * target_size.width + column)];
                    target = {};
                    auto const* source_row = pixels.data() + (static_cast<std::int64_t>(row) * vertical_factor * size.width +
                                                              static_cast<std::int64_t>(column) * horizontal_factor);
                    float sum_x = 0.0f;
                    float sum_y = 0.0f;
                    float sum_z = 0.0f;
                    std::int32_t sample_count = 0;
                    for (std::int32_t block_row = 0; block_row != vertical_factor; ++block_row) {
                        auto const* source = source_row;
                        for (std::int32_t block_column = 0; block_column != horizontal_factor; ++block_column) {
                            auto const weight = source->w;
                            if (weight > 0.0f) {
                                sum_x = sum_x + source->x;
                                target.x = sum_x;
                                sum_y = source->y + target.y;
                                sum_z = source->z + target.z;
                                target.y = sum_y;
                                target.z = sum_z;
                                target.w = weight + target.w;
                                ++sample_count;
                            }
                            ++source;
                        }
                        source_row += size.width;
                    }
                    if (sample_count < 1) {
                        continue;
                    }
                    auto length_squared = sum_y * sum_y;
                    length_squared = sum_x * sum_x + length_squared;
                    length_squared = sum_z * sum_z + length_squared;
                    auto const length = std::sqrt(length_squared);
                    if (!(length < MINIMUM_NORMAL_LENGTH)) {
                        auto const inverse = 1.0f / length;
                        target.x = sum_x * inverse;
                        target.y = sum_y * inverse;
                        target.z = sum_z * inverse;
                        if (static_cast<double>(length) < 0.2) {
                            target.x = 0.0f;
                            target.y = 0.0f;
                            target.z = 1.0f;
                        }
                    } else {
                        target.x = 0.0f;
                        target.y = 0.0f;
                        target.z = 0.0f;
                        target.x = 0.0f;
                        target.y = 0.0f;
                        target.z = 1.0f;
                    }
                    target.w = target.w / block_area;
                }
            }
        }
    }
    pixels.swap(scaled.pixels);
    size = target_size;
}

void NormalImage::dither_alpha() {
    engine::PseudoNumberGeneratorMT19937 generator(0x1571);
    auto count = static_cast<std::int64_t>(size.height) * static_cast<std::int64_t>(size.width);
    if (static_cast<std::uint32_t>(count) == 0) {
        return;
    }
    auto* pixel = pixels.data();
    do {
        auto const alpha = pixel->w;
        if (alpha > 0.0f && alpha < 1.0f) {
            auto const noise = generator.next_fraction();
            pixel->w = !(alpha + noise >= 1.0f) ? 0.0f : 1.0f;
        }
        ++pixel;
        --count;
    } while (count != 0);
}

std::uint8_t NormalImage::color_channel(float value) {
    auto scaled = value * 0.5f + 0.5f;
    scaled = scaled * 254.0f;
    if (!(scaled > 0.0f)) {
        return 0;
    }
    if (!(scaled < BYTE_MAXIMUM)) {
        return 0xff;
    }
    return static_cast<std::uint8_t>(rounded_channel(scaled));
}

std::uint8_t alpha_channel(float value) {
    if (!(value > 0.0f)) {
        return 0;
    }
    if (!(value < 1.0f)) {
        return 0xff;
    }
    return static_cast<std::uint8_t>(rounded_channel(value * BYTE_MAXIMUM));
}

void NormalImage::pack(engine::Bitmap* bitmap) const {
    auto count = static_cast<std::int64_t>(size.height) * static_cast<std::int64_t>(size.width);
    if (static_cast<std::uint32_t>(count) == 0) {
        return;
    }
    auto const* normal = pixels.data();
    std::int64_t index = 0;
    do {
        engine::PackedColor color = {.channels = bitmap->pixels[index]};
        color.set_red(color_channel(normal->x));
        color.set_green(color_channel(normal->y));
        color.set_blue(color_channel(normal->z));
        color.set_alpha(alpha_channel(normal->w));
        bitmap->pixels[index] = color.channels;
        ++normal;
        ++index;
        --count;
    } while (count != 0);
}

void prepare_view(engine::ViewState& view_state, engine::Vector3<float> const& center, std::int32_t top_view, float angle, float radius,
                  float vertical_radius, engine::ViewportRectangle const& rectangle) {
    view_state.render_layer_mask = 0xffffffff;
    view_state.render_flags = 0;
    view_state.viewport = {rectangle.x, rectangle.y, rectangle.width, rectangle.height};
    view_state.level_of_detail_distance_scale = 0;
    view_state.level_of_detail_distance_bias = 0;
    engine::Matrix4x3rm<float> view_matrix;
    std::uint8_t const properties = 1;
    if (top_view != 0) {
        auto const depth = vertical_radius * 1.01f;
        auto const eye_distance = depth + NEAR_PLANE;
        view_matrix.set_rotation_around_x(engine::radians(90.0f));
        view_matrix.translate_locally(-center.x, -center.y, -center.z);
        view_matrix.rows[2][3] = view_matrix.rows[2][3] - eye_distance;
        view_state.set_view(view_matrix, properties);
        view_state.set_orthographic(-radius, radius, -radius, radius, NEAR_PLANE, depth * 2.0f + NEAR_PLANE);
        return;
    }
    auto const depth = radius * 1.42f;
    auto const eye_distance = depth + NEAR_PLANE;
    view_matrix.set_rotation_around_y(angle + engine::radians(180.0f));
    view_matrix.translate_locally(-center.x, -center.y, -center.z);
    view_matrix.rows[2][3] = view_matrix.rows[2][3] - eye_distance;
    view_state.set_view(view_matrix, properties);
    view_state.set_orthographic(-radius, radius, -vertical_radius, vertical_radius, NEAR_PLANE, depth * 2.0f + NEAR_PLANE);
}

bool SpriteCapture::read_depth_pixels() {
    auto readback = context->renderer->create_pixel_buffer_object();
    auto const format = g_buffer->linear_depth_texture->format;
    if (format != engine::PixelFormat::r32_float) {
        job->add_error_formatted("Unsupported depth buffer pixel format: %d\n", static_cast<std::uint64_t>(static_cast<std::uint8_t>(format)));
        return false;
    }
    if (!readback.get()->start_read(context, g_buffer->linear_depth_frame_buffer.get(), 0, rectangle, engine::PixelFormat::r32_float, false)) {
        return true;
    }
    depths->resize(static_cast<std::size_t>(static_cast<std::int64_t>(size.height) * static_cast<std::int64_t>(size.width)));
    readback.get()->finish_read(context, false, depths->data());
    return true;
}

bool SpriteCapture::read_normal_pixels(engine::PixelFormat format) {
    auto* const renderer = context->renderer;
    auto readback = renderer->create_pixel_buffer_object();
    auto const format_value = static_cast<std::uint8_t>(format);
    if (format != engine::PixelFormat::rgba8 && format != engine::PixelFormat::rgb10a2 && format != engine::PixelFormat::rgba16_float) {
        job->add_error_formatted("Unsupported normal buffer pixel format: %d\n", static_cast<std::uint64_t>(format_value));
        return false;
    }
    if (!readback.get()->start_read(context, g_buffer->deferred_frame_buffer.get(), 2, rectangle, format, false)) {
        return true;
    }
    auto const area = static_cast<std::int32_t>(static_cast<std::uint32_t>(size.width) * static_cast<std::uint32_t>(size.height));
    auto const bytes_per_pixel = format == engine::PixelFormat::rgba16_float ? 8 : 4;
    auto raw = std::vector<std::byte>(static_cast<std::size_t>(area) * static_cast<std::size_t>(bytes_per_pixel));
    readback.get()->finish_read(context, false, raw.data());
    image->size = size;
    image->pixels.clear();
    auto const count = static_cast<std::int64_t>(area);
    image->pixels.resize(static_cast<std::size_t>(count));
    if (format == engine::PixelFormat::rgba8) {
        engine::log_verbose("NormalFormat: RGBA8\n");
        convert_rgba8_normals(raw, image->pixels);
    } else if (format == engine::PixelFormat::rgb10a2) {
        engine::log_verbose("NormalFormat: RGB10A2\n");
        convert_rgb10a2_normals(raw, image->pixels);
    } else {
        engine::log_verbose("NormalFormat: RGB16F\n");
        convert_rgba16_float_normals(raw, image->pixels);
    }
    return true;
}

bool SpriteCapture::capture_views() {
    auto* const renderer = context->renderer;
    for (std::int32_t pass = 0; pass != 2; ++pass) {
        auto const normals_pass = pass == 0;
        engine::RenderTargetClear const keep_buffers{};
        context->set_render_target(g_buffer->linear_depth_frame_buffer.get(), rectangle, &keep_buffers);
        auto const depth_buffers = engine::ClearBuffer::depth | engine::ClearBuffer::stencil;
        context->clear(&depth_buffers, 0, 0);
        game_object->render_tree(view_state, true);
        engine::flush_render_queue(context);
        context->set_render_target(g_buffer->deferred_frame_buffer.get(), rectangle, &keep_buffers);
        auto const color_buffers = engine::ClearBuffer::color;
        context->clear(&color_buffers, normals_pass ? 0xff : 0xff00, 0);
        game_object->render_tree(view_state, true);
        engine::flush_render_queue(context);
        auto readback = renderer->create_pixel_buffer_object();
        if (readback.get()->start_read(context, g_buffer->deferred_frame_buffer.get(), 0, rectangle, engine::PixelFormat::rgba8, false)) {
            auto created = engine::create_bitmap();
            std::swap(created, (*bitmaps)[static_cast<std::size_t>(pass)]);
            created.reset();
            auto* const bitmap = (*bitmaps)[static_cast<std::size_t>(pass)].get();
            bitmap->set_size({size.width, size.height});
            readback.get()->finish_read(context, false, bitmap->pixels.get());
        }
        if (!normals_pass) {
            continue;
        }
        if (!read_depth_pixels()) {
            return false;
        }
        auto const normal_format = g_buffer->normal_texture->format;
        if (!read_normal_pixels(normal_format)) {
            return false;
        }
    }
    return true;
}

float OcclusionTracer::device_depth(float depth) const {
    auto const normalized = (depth - view_state->near) / (view_state->far - view_state->near);
    return engine::depth_range_zero_to_one() ? normalized : normalized * 2.0f - 1.0f;
}

engine::Vector3<float> OcclusionTracer::unprojected(engine::Vector4<float> const& device) const {
    auto const clip = *inverse_view_projection * device;
    return {.x = clip.x / clip.w, .y = clip.y / clip.w, .z = clip.z / clip.w};
}

float OcclusionTracer::occluded_fraction(engine::Vector4<float> device, float depth) const {
    device.z = device_depth(depth);
    auto const approach = unprojected(device) - view_direction;
    engine::Vector3<float> origin;
    {
        engine::RayIntersection intersection(std::numeric_limits<float>::max());
        intersection.trace_flags |= engine::SceneQueryMode::alpha_test_non_solid;
        engine::Ray const approach_ray = {.origin = approach, .direction = view_direction};
        auto const hit = game_object->intersect_ray(&intersection, &approach_ray);
        if (hit && intersection.distance < 1.0f) {
            auto const offset = intersection.hit_plane.normal * 0.01f;
            origin = intersection.hit_position + offset;
        } else {
            device.z = device_depth(depth - 0.01f);
            origin = unprojected(device);
        }
    }
    auto const mode = engine::SceneQueryMode::alpha_test_non_solid;
    std::uint32_t hits = 0;
    for (std::int32_t ray = 0; ray < ray_count; ++ray) {
        auto const azimuth = static_cast<float>(engine::random_fraction() * static_cast<double>(engine::radians(360.0f)));
        auto const elevation = static_cast<float>(engine::random_fraction() * static_cast<double>(engine::radians(90.0f)));
        engine::Vector3<float> direction;
        engine::GraphTools::direction_from_angles(direction, elevation, azimuth);
        engine::Ray const occlusion_ray = {.origin = origin, .direction = direction};
        hits += game_object->intersects_ray(ALL_LAYERS, &mode, &occlusion_ray) ? 1u : 0u;
    }
    return static_cast<float>(hits) / static_cast<float>(ray_count);
}

void OcclusionTracer::darken_row(std::int32_t row) const {
    engine::Vector4<float> device = {.x = 0.0f, .y = (static_cast<float>(row) + 0.5f) / static_cast<float>(height) * 2.0f - 1.0f, .z = 0.0f, .w = 1.0f};
    for (std::int32_t column = 0; column < width; ++column) {
        auto& pixel = bitmap->pixels[static_cast<std::size_t>(static_cast<std::int64_t>(bitmap->size.width) * row + column)];
        engine::PackedColor color = {.channels = pixel};
        if (color.alpha() == 0) {
            continue;
        }
        auto fraction = 0.0f;
        if (scale != 0.0f) {
            device.x = (static_cast<float>(column) + 0.5f) / static_cast<float>(width) * 2.0f - 1.0f;
            fraction = occluded_fraction(device, (*depths)[static_cast<std::size_t>(static_cast<std::int64_t>(row) * width + column)]);
        }
        auto const occlusion = scale * (fraction - threshold);
        auto const brightness = occlusion > 0.0f ? 1.0f - std::fmin(occlusion, 1.0f) : 1.0f;
        engine::Vector3<float> fractions;
        color.linear_rgb_fractions(fractions);
        fractions.x = fractions.x * brightness;
        fractions.y = fractions.y * brightness;
        fractions.z = brightness * fractions.z;
        auto const alpha = color.alpha();
        color.set_from_linear_rgb(fractions);
        color.set_alpha(alpha);
        pixel = color.channels;
    }
}
}

bool render_tree_it_sprite_tile(TreeTool const* tool, engine::JobState* job, engine::RendererContext* context, engine::MainView* g_buffer, std::int32_t top_view,
                                engine::Vector3<float> const* center, SceneObjectInstance* instance, engine::Bitmap* sprite_bitmap,
                                engine::Bitmap* normal_bitmap, engine::gui::Size tile_size, engine::gui::Point tile_offset, float angle, float radius,
                                float vertical_radius) {
    auto const size = g_buffer->size;
    engine::ViewportRectangle const rectangle = {.x = 0, .y = 0, .width = size.width, .height = size.height};
    auto const center_value = *center;
    engine::ViewState view_state;
    prepare_view(view_state, center_value, top_view, angle, radius, vertical_radius, rectangle);
    auto const saved_target = context->retained_render_target();
    auto const saved_viewport = engine::current_viewport(context);
    engine::Renderer::set_current_matrices(&view_state.projection, &view_state.view, engine::CurrentMatricesFlag::model_view_is_similarity);
    engine::RenderLayerFilter::instance().set(&NO_LAYERS, false);
    std::array<engine::IntrusivePointer<engine::Bitmap>, 2> bitmaps;
    NormalImage image;
    std::vector<float> depths;
    auto* const game_object = instance->game_object.get();
    if (game_object != nullptr) {
        SpriteCapture capture = {
            .job = job,
            .context = context,
            .g_buffer = g_buffer,
            .game_object = game_object,
            .view_state = &view_state,
            .rectangle = &rectangle,
            .size = size,
            .bitmaps = &bitmaps,
            .image = &image,
            .depths = &depths,
        };
        if (!capture.capture_views()) {
            return false;
        }
    }
    engine::RenderTargetClear const keep_buffers{};
    context->set_render_target(static_cast<engine::FrameBuffer*>(saved_target.get()), &saved_viewport, &keep_buffers);
    engine::RenderLayerFilter::instance().set(&ALL_LAYERS, true);
    auto* const color_bitmap = bitmaps[0].get();
    if (color_bitmap == nullptr || bitmaps[1].get() == nullptr) {
        return false;
    }
    if (image.size.width != color_bitmap->size.width || image.size.height != color_bitmap->size.height) {
        return false;
    }
    auto const& settings = tool->settings;
    auto const requested_strength = settings.fix_simple_lighting_normals_strength;
    auto const strength = requested_strength > 0.0f ? std::fmin(requested_strength, 1.0f) : 0.0f;
    auto const fix_simple_lighting = settings.fix_simple_lighting_normals && strength > 0.0f;
    engine::log_verbose("Normalizing (%d)\n", static_cast<std::int32_t>(fix_simple_lighting));
    if (normalize_normals(image.pixels, fix_simple_lighting, strength)) {
        engine::log_verbose("Simple lighting normals found and fixed\n");
    }
    combine_captures(color_bitmap, bitmaps[1].get(), image, settings.ambient_scale, settings.ambient_bias);
    color_bitmap->fix_zero_alpha(true, false);
    if (settings.occlusion_ray_count > 0 && game_object != nullptr) {
        auto const width = color_bitmap->size.width;
        auto const height = color_bitmap->size.height;
        ASSERT(depths.size() == (static_cast<std::size_t>(width) * static_cast<std::size_t>(height)));
        engine::ColladaTimer const timer("occlusion", 1, engine::LogLevel::notice);
        auto const view_direction = view_state.camera.rotate_vector({.x = 0.0f, .y = 0.0f, .z = -1.0f});
        engine::Matrix4x4<float> inverse_view_projection;
        engine::invert_matrix4x4_dispatched(view_state.view_projection(), inverse_view_projection);
        OcclusionTracer const tracer = {
            .width = width,
            .height = height,
            .bitmap = color_bitmap,
            .game_object = game_object,
            .depths = &depths,
            .view_state = &view_state,
            .inverse_view_projection = &inverse_view_projection,
            .ray_count = settings.occlusion_ray_count,
            .scale = settings.occlusion_scale,
            .threshold = settings.occlusion_threshold,
            .view_direction = view_direction,
        };
        engine::ParallelOptions const options = {.thread_count = engine::AUTOMATIC_THREAD_COUNT, .priority = engine::parallel_priority()};
        options.parallel_for_each(0, height, [&tracer](std::int32_t row) { tracer.darken_row(row); });
    }
    if (size.width != tile_size.width || size.height != tile_size.height) {
        color_bitmap->resize({tile_size.width, tile_size.height}, true, true);
        if (image.size.width != tile_size.width || image.size.height != tile_size.height) {
            image.downscale(tile_size);
        }
    }
    image.dither_alpha();
    auto packed = engine::create_bitmap();
    packed->set_size({image.size.width, image.size.height});
    image.pack(packed.get());
    packed->fix_zero_alpha(true, true);
    color_bitmap->copy_rectangle(0, 0, color_bitmap->size.width, color_bitmap->size.height, tile_offset.x, tile_offset.y, sprite_bitmap->size.width,
                                 sprite_bitmap->size.height, sprite_bitmap->pixels.get());
    packed->copy_rectangle(0, 0, packed->size.width, packed->size.height, tile_offset.x, tile_offset.y,
                                  normal_bitmap->size.width, normal_bitmap->size.height, normal_bitmap->pixels.get());
    return true;
}
}
