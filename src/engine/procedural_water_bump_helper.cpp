#include "engine/procedural_water_bump_helper.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/csv_helper.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/material_shader.hpp"
#include "engine/partial_texture.hpp"
#include "engine/render_pass_creation.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/shader_program.hpp"
#include "engine/shared_resource.hpp"
#include "engine/system.hpp"
#include "engine/texture.hpp"
#include "engine/tick_entity_data.hpp"
#include "engine/time_service.hpp"
#include "engine/universal_render_program.hpp"
#include "engine/water_bump_compute_job.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>

namespace engine {
ProceduralWaterBumpHelper::Impl::Impl() {
    RendererContextLock const lock(Renderer::instance());
    {
        FilePath const path("base:data/experimental/Waterbump3_quarter.png");
        create_water_bump_texture(128, true, &path, 0.3f);
    }
    compute_running = false;
    compute_job.reset(new WaterBumpComputeJob);
    compute_job->owner = this;
    if (compute_running) {
        compute_job->wait_until_finished();
        compute_running = false;
    }
    auto* const texture = bump_texture.get();
    if (texture != nullptr) {
        compute_job->time = 0.0f;
        update_requested = false;
        compute_job->run();
        texture->set_face_pixels(lock.context, pixels, bump_size * 4, false, 0, -1);
        texture->advance_texture_name();
    }
    register_tick_entity(this, false);
}

ProceduralWaterBumpHelper::Impl::~Impl() {
    unregister_tick_entity(this);
    if (compute_running) {
        compute_job->wait_until_finished();
        compute_running = false;
    }
    compute_job.reset();
    bump_texture.reset();
    if (source_texels != nullptr) {
        free_aligned_elements(source_texels);
        source_texels = nullptr;
    }
    if (work_allocation != nullptr) {
        free_aligned_elements(work_allocation);
        work_allocation = nullptr;
        work_buffer = nullptr;
        pixels = nullptr;
    }
    bump_size = 0;
}

void ProceduralWaterBumpHelper::Impl::tick(TickEntityData const* data) {
    if (data->paused || !data->last_step) {
        return;
    }
    RendererContextAcquisition acquisition(Renderer::instance());
    auto const wrapped_time = engine_time().frame_end_wrapped_time;
    if (compute_running) {
        auto* const context = acquisition.lock.context;
        compute_job->wait_until_finished();
        compute_running = false;
        auto* const texture = bump_texture.get();
        if (texture == nullptr) {
            return;
        }
        texture->set_face_pixels(context, pixels, bump_size * 4, false, 0, -1);
        texture->advance_texture_name();
    } else if (bump_texture == nullptr) {
        return;
    }
    compute_job->time = wrapped_time;
    update_requested = true;
}

namespace {
constexpr std::uint32_t CACHE_LINE_INVALID_MASK = 0xffff000f;

constexpr std::uint32_t DEFAULT_ALIGNMENT = 0x10;

constexpr std::uint32_t ALIGNMENT_MASK = 0xffff;

constexpr float SIGNED_CHANNEL_MINIMUM = -127.0f;

float signed_channel(std::uint32_t byte) {
    auto const shifted = static_cast<float>(byte) + -128.0f;
    if (!(shifted <= SIGNED_CHANNEL_MINIMUM)) {
        return std::fmin(shifted, 127.0f);
    }
    return SIGNED_CHANNEL_MINIMUM;
}

float alpha_channel(std::uint32_t byte) {
    auto const limited = std::fmin(static_cast<float>(byte), 255.0f);
    if (byte == 0) {
        return 0.0f;
    }
    return limited;
}
}

void ProceduralWaterBumpHelper::Impl::create_water_bump_texture(std::int32_t size, bool converts_height_to_normals, FilePath const* path, float scale) {
    engine::JobState job;
    bump_texture.reset();
    if (source_texels != nullptr) {
        engine::free_aligned_elements(source_texels);
        source_texels = nullptr;
    }
    if (work_allocation != nullptr) {
        engine::free_aligned_elements(work_allocation);
        work_allocation = nullptr;
        work_buffer = nullptr;
        pixels = nullptr;
    }
    bump_size = 0;
    ASSERT(size > 0 && std::has_single_bit(static_cast<std::uint32_t>(size)));
    if (size < 2) {
        bump_size = 1;
        return;
    }
    auto const cache_line = engine::System::processor_information(engine::ProcessorInformation::cache_line_size);
    auto const alignment = (cache_line & CACHE_LINE_INVALID_MASK) == 0 && cache_line != 0 ? cache_line : DEFAULT_ALIGNMENT;
    auto bitmap = engine::load_bitmap(job, *path);
    if (bitmap.get() == nullptr) {
        bump_size = size;
        return;
    }
    auto edge = bitmap->size.width;
    if (edge > size || bitmap->size.height != edge) {
        bitmap->resize({.width = size, .height = size}, false, true);
        edge = size;
    }
    if (converts_height_to_normals) {
        bitmap->convert_height_to_normals(scale, true, true, true, 1);
    }
    auto const texel_count = static_cast<std::uint32_t>(edge) * static_cast<std::uint32_t>(edge);
    auto* const texels = static_cast<float*>(allocate_aligned_elements(alignment & ALIGNMENT_MASK, sizeof(float), texel_count * 4));
    source_texels = texels;
    if (edge >= 1) {
        auto const stride = static_cast<std::int64_t>(bitmap->size.width);
        auto const* row = bitmap->pixels.get();
        std::uint32_t output_index = 0;
        for (std::int32_t y = 0; y != edge; ++y) {
            for (std::int32_t x = 0; x != edge; ++x) {
                auto const pixel = row[x];
                auto* const texel = texels + output_index;
                texel[0] = signed_channel(pixel & 0xff);
                texel[1] = signed_channel((pixel >> 8) & 0xff);
                texel[2] = signed_channel((pixel >> 16) & 0xff);
                texel[3] = alpha_channel(pixel >> 24);
                output_index += 4;
            }
            row += stride;
        }
    }
    bitmap.reset();
    normal_map_channels = engine::NormalMapChannels::rgb;
    engine::BitmapSize const texture_size = {.width = edge, .height = edge};
    engine::TextureFlag texture_flags = {};
    bump_texture = engine::create_blank_texture(&texture_size, engine::PixelFormat::rgba8, &texture_flags);
    auto* const work = allocate_aligned_elements(alignment & ALIGNMENT_MASK, static_cast<std::size_t>(texel_count) * 9 * sizeof(float), 1);
    work_allocation = work;
    if (work != nullptr) {
        work_buffer = work;
        pixels = static_cast<std::byte*>(work) + (static_cast<std::uint64_t>(texel_count) << 5);
    }
    bump_size = edge;
}
}
