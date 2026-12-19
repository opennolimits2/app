#include "nolimits/main_application.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/color.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/file_path.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "nolimits/main.hpp"
#include "nolimits/poisson_disc_sampler.hpp"
#include "nolimits/screenshot.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/user_interface.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <vector>

namespace nolimits {
PosterScreenshot::~PosterScreenshot() {
    pixel_reader.reset();
}

namespace {
constexpr std::uint32_t PAIRED_OBJECT_MASK = 0xfffb37fe;

constexpr std::uint32_t paired_render_flags = 0xffff2ed7;

constexpr std::int32_t RECOVERY_CHUNK_DIVISOR = 1000;

constexpr std::int32_t ACCUMULATION_CHUNK_DIVISOR = 2000;

constexpr std::int32_t RESOLVE_CHUNK_DIVISOR = 200;

constexpr std::int32_t MAXIMUM_SAMPLE_COUNT = 0x101;

constexpr float POSTER_PIXEL_SCALE_NUMERATOR = 2.0f;

void fill_alpha(std::uint32_t* pixels, std::int64_t pixel_count) {
    for (std::int64_t index = 0; index < pixel_count; ++index) {
        engine::PackedColor color{.channels = pixels[index]};
        color.set_channel(3, 0xff);
        pixels[index] = color.channels;
    }
}
}

void PosterScreenshot::initialize(engine::gui::Size const* size, std::int32_t multiple_count, PosterQuality pattern, bool recovers_alpha,
                                    bool transparent_pass) {
    alpha_recovery_passes = recovers_alpha;
    transparent = transparent_pass;
    tile_size = *size;
    multiple = multiple_count;
    poster_size = {.width = static_cast<std::int32_t>(static_cast<std::uint32_t>(size->width) * static_cast<std::uint32_t>(multiple_count)),
                   .height = static_cast<std::int32_t>(static_cast<std::uint32_t>(size->height) * static_cast<std::uint32_t>(multiple_count))};
    sample_pattern = pattern;
    viewport = {.x = 0, .y = 0, .width = size->width, .height = size->height};
    accumulation_buffer.reset();
    auto const pixel_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(size->width) * static_cast<std::uint32_t>(size->height));
    auto const float_count = pixel_count * 4;
    accumulation_buffer = std::make_unique<float[]>(static_cast<std::size_t>(float_count));
    poster_bitmap.reset(new engine::Bitmap());
    engine::BitmapSize const bitmap_size = {.width = poster_size.width, .height = poster_size.height};
    poster_bitmap->set_size(bitmap_size);
    pixel_scale = {.x = POSTER_PIXEL_SCALE_NUMERATOR / static_cast<float>(poster_size.width),
                   .y = POSTER_PIXEL_SCALE_NUMERATOR / static_cast<float>(poster_size.height)};
    sample_offsets.clear();
    if (pattern != PosterQuality::off) {
        PoissonDiscSampler sampler;
        engine::Vector2<float> const origin = {.x = 0, .y = 0};
        auto radius = pattern == PosterQuality::low ? 0.4f : 0.5f;
        if (pattern == PosterQuality::high) {
            radius = 0.8f;
        }
        sampler.generate_around(origin, 1.0f, radius, 30, sample_offsets);
        for (auto& sample : sample_offsets) {
            sample = {.x = pixel_scale.x * sample.x, .y = pixel_scale.y * sample.y};
        }
    }
    if (pattern == PosterQuality::off || sample_offsets.empty()) {
        sample_offsets.resize(sample_offsets.size() + 1);
        sample_offsets[0] = {.x = 0, .y = 0};
    }
    sample_count = std::min(static_cast<std::int32_t>(sample_offsets.size()), MAXIMUM_SAMPLE_COUNT);
    swapped_channels = engine::Renderer::instance()->get_boolean(engine::RendererBoolean::bgra_read_preferred);
    auto const buffer_pixels =
        static_cast<std::size_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(size->height) * static_cast<std::uint32_t>(size->width)));
    pixels = std::make_unique_for_overwrite<std::uint32_t[]>(buffer_pixels);
    if (alpha_recovery_passes != 0) {
        white_background_pixels = std::make_unique_for_overwrite<std::uint32_t[]>(buffer_pixels);
    }
    pixel_reader = engine::Renderer::instance()->create_pixel_buffer_object();
    finished = false;
    tile_size_mismatch = false;
    current_pass = -1;
}

void PosterScreenshot::release_capture_buffers() {
    pixel_reader.reset();
    accumulation_buffer.reset();
    pixels.reset();
    white_background_pixels.reset();
}

void PosterScreenshot::release_all_buffers() {
    accumulation_buffer.reset();
    poster_bitmap.reset();
    pixels.reset();
    white_background_pixels.reset();
    finished = false;
    pixel_reader.reset();
}

bool PosterScreenshot::save(engine::FilePath const* path) {
    auto* const bitmap = poster_bitmap.get();
    if (bitmap == nullptr) {
        return false;
    }
    if (swapped_channels != 0) {
        auto const pixel_total = static_cast<std::int64_t>(poster_size.width) * static_cast<std::int64_t>(poster_size.height);
        for (std::int64_t index = 0; index < pixel_total; ++index) {
            bitmap->pixels[index] = swapped_red_and_blue(bitmap->pixels[index]);
        }
    }
    auto saver = engine::create_png_bitmap_loader_and_saver(false);
    return saver->save_to_file(bitmap, *path, false, alpha_recovery_passes != 0, 0x9c) == 0;
}

std::int32_t PosterScreenshot::next_pass_index() {
    if (tile_size_mismatch || finished) {
        return -1;
    }
    auto const next = current_pass + 1;
    current_pass = next;
    std::int32_t limit = 0;
    if (poster_size.width >= 1 && poster_size.height >= 1) {
        limit = static_cast<std::int32_t>((static_cast<std::uint32_t>(multiple) * static_cast<std::uint32_t>(multiple) *
                                           static_cast<std::uint32_t>(sample_count))
                                          << alpha_recovery_passes);
    }
    if (next < limit) {
        return next;
    }
    return -1;
}

std::int32_t PosterScreenshot::pass_count() const {
    if (poster_size.width < 1 || poster_size.height < 1) {
        return 0;
    }
    return static_cast<std::int32_t>((static_cast<std::uint32_t>(multiple) * static_cast<std::uint32_t>(multiple) *
                                      static_cast<std::uint32_t>(sample_count))
                                     << alpha_recovery_passes);
}

PosterPass PosterScreenshot::get_pass(std::int32_t index, engine::RenderFrameParameters* parameters) {
    PosterPass pass;
    auto const paired = alpha_recovery_passes;
    auto const odd = static_cast<std::uint32_t>(index) & 1;
    bool const first_of_pair = paired != 0 && odd == 0;
    bool const second_of_pair = paired != 0 && odd != 0;
    auto const pair_index = index >> paired;
    auto const sample = pair_index % sample_count;
    auto const tile_index = pair_index / sample_count;
    auto const pass_x = tile_index % multiple;
    auto const pass_y = tile_index / multiple;
    pass.pass_x = pass_x;
    pass.pass_y = pass_y;
    pass.sample_index = sample;
    pass.first_of_pair = first_of_pair;
    pass.second_of_pair = second_of_pair;
    ASSERT((pass_x | multiple) >= 0);
    auto const clears_accumulation = sample == 0 && paired != 0 && first_of_pair;
    pass.clears_accumulation = clears_accumulation;
    if (sample == sample_count - 1) {
        auto const resolves_tile = paired != 0 && second_of_pair;
        pass.resolves_tile = resolves_tile;
        auto const last_tile = pass_x == multiple - 1 && pass_y == multiple - 1;
        pass.finishes_poster = resolves_tile ? last_tile : false;
    }
    parameters->viewport = viewport;
    auto const frame_flags = parameters->frame_flags;
    if (paired != 0) {
        parameters->frame_flags = frame_flags | engine::RenderFrameFlag::without_gui | engine::RenderFrameFlag::own_clear_color;
        parameters->object_mask &= PAIRED_OBJECT_MASK;
        parameters->render_flags &= paired_render_flags;
        parameters->clear_color = first_of_pair ? 0 : 0xffffffff;
    } else {
        parameters->frame_flags = with_flag(frame_flags, engine::RenderFrameFlag::own_clear_color, transparent) | engine::RenderFrameFlag::without_gui;
        parameters->clear_color = 0;
    }
    if (clears_accumulation && accumulation_buffer != nullptr) {
        auto const pixel_count = static_cast<std::int64_t>(tile_size.width) * static_cast<std::int64_t>(tile_size.height);
        std::memset(accumulation_buffer.get(), 0,static_cast<std::size_t>(pixel_count) * 16);
    }
    ASSERT(multiple > pass_x);
    ASSERT(pass_y >= 0);
    ASSERT(multiple > pass_y);
    auto const sample_position = static_cast<std::size_t>(static_cast<std::int64_t>(sample));
    auto const sample_total = sample_offsets.size();
    ASSERT_VECTOR_INDEX(sample_position, sample_total);
    auto const extent = static_cast<float>(multiple - 1);
    auto const grid_x = static_cast<float>(pass_x) - extent;
    auto const grid_y = static_cast<float>(pass_y) - extent;
    auto const& offset = sample_offsets[sample_position];
    auto const scaled_x = grid_x * pixel_scale.x;
    auto const scaled_y = grid_y * pixel_scale.y;
    parameters->sample_offset = {.x = offset.x - scaled_x, .y = offset.y - scaled_y};
    return pass;
}

void PosterScreenshot::resolve_tile(std::int32_t pass_x, std::int32_t pass_y) {
    auto* const accumulation = accumulation_buffer.get();
    auto* const bitmap = poster_bitmap.get();
    std::uint32_t* const destination = bitmap != nullptr ? bitmap->pixels.get() : nullptr;
    auto const tile_width = tile_size.width;
    auto const tile_height = static_cast<std::int64_t>(tile_size.height);
    auto const tiles_per_row = multiple;
    auto const poster_width = poster_size.width;
    auto const sample_scale = 1.0 / static_cast<double>(sample_count);
    engine::ParallelOptions const options = {.thread_count = engine::AUTOMATIC_THREAD_COUNT, .priority = engine::parallel_priority()};
    auto const chunk = static_cast<std::int32_t>(std::max<std::int64_t>(tile_height / RESOLVE_CHUNK_DIVISOR, 1));
    engine::ParallelRangeBody const body = [=](std::int32_t first_row, std::int32_t end_row) {
        for (auto row = first_row; row < end_row; ++row) {
            for (std::int32_t column = 0; column < tile_width; ++column) {
                auto const* const sample = accumulation + (row * tile_width + column) * 4;
                std::uint32_t color = 0x00c0c0c0;
                auto const alpha = sample[3];
                if (alpha != 0.0f) {
                    engine::Vector4<float> fractions;
                    fractions.x = sample[0] / alpha;
                    fractions.y = sample[1] / alpha;
                    auto const averaged_alpha = static_cast<float>(sample_scale * static_cast<double>(alpha));
                    fractions.z = sample[2] / alpha;
                    fractions.w = averaged_alpha;
                    engine::PackedColor packed;
                    packed.set_from_linear_rgba(fractions);
                    color = packed.channels;
                }
                auto const row_index = tiles_per_row * row + pass_y;
                auto const column_index = tiles_per_row * column + pass_x;
                destination[row_index * poster_width + column_index] = color;
            }
        }
    };
    options.parallel_for_chunked(0, static_cast<std::int32_t>(tile_height), chunk, body);
}

void PosterScreenshot::capture_pass(engine::RendererContext* context, PosterPass const* pass, engine::FrameBuffer* frame_buffer) {
    auto* const reader = pixel_reader.get();
    auto const pixel_count = static_cast<std::int64_t>(tile_size.height) * static_cast<std::int64_t>(tile_size.width);
    if (frame_buffer != nullptr) {
        auto const second_of_pair = pass->second_of_pair;
        auto const format = swapped_channels ? engine::PixelFormat::bgra8 : engine::PixelFormat::rgba8;
        auto const read_started = reader->start_read(context, frame_buffer, 0, &viewport, format, false);
        if (second_of_pair) {
            if (read_started) {
                reader->finish_read(context, false, white_background_pixels.get());
                fill_alpha(white_background_pixels.get(), pixel_count);
            }
            auto* const black_pixels = pixels.get();
            auto* const white_pixels = white_background_pixels.get();
            auto const swapped = swapped_channels;
            auto const count = static_cast<std::int32_t>(static_cast<std::uint32_t>(tile_size.height) * static_cast<std::uint32_t>(tile_size.width));
            engine::ParallelOptions const options = {.thread_count = engine::AUTOMATIC_THREAD_COUNT, .priority = engine::parallel_priority()};
            auto const chunk = std::max(count / RECOVERY_CHUNK_DIVISOR, 1);
            engine::ParallelRangeBody const body = [=](std::int32_t first_pixel, std::int32_t end_pixel) {
                for (auto pixel = first_pixel; pixel < end_pixel; ++pixel) {
                    recover_screenshot_pixel(black_pixels[pixel], white_pixels[pixel], swapped);
                }
            };
            options.parallel_for_chunked(0, count, chunk, body);
        } else if (read_started) {
            reader->finish_read(context, false, pixels.get());
            fill_alpha(pixels.get(), pixel_count);
        }
    }
    if (!pass->first_of_pair) {
        auto* const accumulation = accumulation_buffer.get();
        auto const* const source = pixels.get();
        auto const count = static_cast<std::int32_t>(static_cast<std::uint32_t>(tile_size.height) * static_cast<std::uint32_t>(tile_size.width));
        engine::ParallelOptions const options = {.thread_count = engine::AUTOMATIC_THREAD_COUNT, .priority = engine::parallel_priority()};
        auto const chunk = std::max(count / ACCUMULATION_CHUNK_DIVISOR, 1);
        engine::ParallelRangeBody const body = [=](std::int32_t first_pixel, std::int32_t end_pixel) {
            for (auto pixel = first_pixel; pixel < end_pixel; ++pixel) {
                engine::PackedColor const packed = {.channels = source[pixel]};
                engine::Vector4<float> fractions;
                packed.linear_fractions(fractions);
                auto* const sample = accumulation + static_cast<std::int64_t>(pixel) * 4;
                sample[0] = fractions.x * fractions.w + sample[0];
                sample[1] = fractions.y * fractions.w + sample[1];
                sample[2] = fractions.z * fractions.w + sample[2];
                sample[3] = fractions.w + sample[3];
            }
        };
        options.parallel_for_chunked(0, count, chunk, body);
    }
    if (pass->resolves_tile) {
        resolve_tile(pass->pass_x, pass->pass_y);
        if (pass->finishes_poster) {
            finished = true;
        }
    }
}
}
