#include "engine/render_pass_creation.hpp"

#include "engine/allege.hpp"
#include "engine/background_job.hpp"
#include "engine/cube_map.hpp"
#include "engine/file_path.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/main_view.hpp"
#include "engine/material.hpp"
#include "engine/reflection_cube_map_mipmap_job.hpp"
#include "engine/render_targets.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/shared_resource.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/system.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/view_state.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>

namespace engine {
namespace {
constexpr TextureFlag brdf_lookup_texture_flags = clamped_texture_flags | TextureFlag::no_compress | TextureFlag::no_resize;

constexpr TextureFlag cube_map_texture_flags =
    TextureFlag::srgb | TextureFlag::streaming | TextureFlag::cube_map | clamped_texture_flags | TextureFlag::trilinear_filter | TextureFlag::mipmaps;

constexpr std::uint16_t g_buffer_flags = 0xb;

constexpr std::int32_t FACE_COUNT = 6;
}

ReflectionCubeMapHelper::ReflectionCubeMapHelper() {
    resolution = 0x100;
    auto* const renderer = engine::Renderer::instance();
    capability_flag = renderer->get_boolean(RendererBoolean::bgra_read_preferred);
    up_to_date = false;
    inverted_capability_flag = !renderer->get_boolean(RendererBoolean::seamless_cube_maps);
    immediate_capture = false;
    incremental_update = false;
    job_running = false;
    state = ReflectionCubeMapUpdateState::idle;
    capture_position = {};
    last_update_milliseconds = 0;
    progress = 0;
    wait_frames = 0;
    source_cube_map = std::make_unique<engine::CubeMap>();
    source_cube_map->allocate(resolution, engine::PixelFormat::rgba8);
}

void ReflectionCubeMapHelper::request_update(std::uint32_t time, std::uint32_t interval) {
    if (incremental_update) {
        return;
    }
    if (time - last_update_milliseconds < interval) {
        return;
    }
    last_update_milliseconds = time;
    up_to_date = false;
    incremental_update = true;
}

bool ReflectionCubeMapHelper::initialize() {
    engine::JobState job;
    auto* const renderer = engine::Renderer::instance();
    auto const core_profile = engine::core_profile_context();
    engine::TextureLoadOptions const options = {.values = {2, 0, 0, static_cast<std::uint8_t>(core_profile ? 3 : 2), 0, 0,
                                                         static_cast<std::uint8_t>(core_profile ? 0 : 2), 0, 0,
                                                         static_cast<std::uint8_t>(core_profile ? 0 : 3), 0, 0}};
    {
        engine::FilePath const path("base:data/textures/nl3d/brdfLUT_nl3d.png");
        auto flags = brdf_lookup_texture_flags;
        brdf_lookup_texture = engine::load_texture(job, path, core_profile ? engine::PixelFormat::rg8 : engine::PixelFormat::luminance8_alpha8, &flags, &options);
    }
    auto succeeded = false;
    if (renderer->get_boolean(RendererBoolean::frame_buffer_objects)) {
        auto cube_flags = cube_map_texture_flags;
        cube_map = engine::create_cube_render_texture(resolution, engine::PixelFormat::rgba8, &cube_flags);
        if (cube_map != nullptr) {
            if (pixel_buffer == nullptr) {
                engine::log_verbose("Global reflecion cube map helper\n");
                pixel_buffer = renderer->create_pixel_buffer_object();
            }
            view.reset();
            std::uint16_t const flags = g_buffer_flags;
            engine::gui::Size const size = {.width = resolution, .height = resolution};
            view = engine::create_g_buffer(job, size, size, 0, &flags);
            succeeded = view != nullptr;
        }
    }
    if (!succeeded) {
        cube_map = {};
        view.reset();
        pixel_buffer.reset();
        brdf_lookup_texture = {};
    }
    if (auto const* const texture = cube_map.get(); texture != nullptr) {
        auto const levels = static_cast<std::int32_t>(texture->level_count);
        reflection_cube_map_mip_parameters().x = levels >= 2 ? static_cast<float>(texture->size.width) : 0.0f;
        reflection_cube_map_mip_parameters().y = static_cast<float>((levels > 2 ? levels : 2) - 2);
    }
    return succeeded;
}

namespace {
void upload_face_levels(ReflectionCubeMapHelper& helper, engine::RendererContext* context, engine::Texture* texture, std::int32_t face,
                        std::uint32_t resolution) {
    auto const format = helper.source_cube_map->pix_format;
    if (format != engine::PixelFormat::rgba8 && format != engine::PixelFormat::rgba32_float) {
        engine::log_detail("Error: updateTexture with Format: %d\n", static_cast<std::int32_t>(format));
        ASSERT(false);
    }
    auto const inverted = helper.capability_flag;
    auto size = resolution;
    std::int32_t level = 0;
    bool more;
    do {
        auto const* const pixels = helper.source_cube_map->face(face, level);
        if (format == engine::PixelFormat::rgba32_float) {
            texture->set_pixels(context, pixels, static_cast<std::int32_t>(size * 16), level, face);
        } else {
            texture->set_face_pixels(context, pixels, static_cast<std::int32_t>(size * 4), inverted, level, face);
        }
        more = size > 1;
        size >>= 1;
        ++level;
    } while (more);
}
}

bool ReflectionCubeMapHelper::start_capture_read(engine::RendererContext* context, bool asynchronous) {
    auto* const view = this->view.get();
    if (view == nullptr) {
        return false;
    }
    auto* const cache = pixel_buffer.get();
    if (cache == nullptr) {
        return false;
    }
    ViewportRectangle const viewport = {.x = 0, .y = 0, .width = resolution, .height = resolution};
    auto* const frame_buffer = view->postfx_frame_buffers[view->postfx_current_index].get();
    auto const format = capability_flag ? engine::PixelFormat::bgra8 : engine::PixelFormat::rgba8;
    return cache->start_read(context, frame_buffer, 0, &viewport, format, asynchronous);
}

bool ReflectionCubeMapHelper::finish_capture_read(engine::RendererContext* context) {
    if (view == nullptr) {
        return false;
    }
    auto* const cache = pixel_buffer.get();
    if (cache == nullptr) {
        return false;
    }
    if (cache->start_read_result == StartReadResult::failure) {
        return false;
    }
    auto* const destination = source_cube_map->face(capture_face, 0);
    return cache->finish_read(context, true, destination);
}

engine::Texture* ReflectionCubeMapHelper::upload_captured_faces(engine::RendererContext* context) {
    for (std::int32_t face = 0; face < FACE_COUNT; ++face) {
        auto* const texture = cube_map.get();
        if (texture == nullptr) {
            return nullptr;
        }
        auto const resolution = static_cast<std::uint32_t>(this->resolution);
        if (resolution == 0) {
            return texture;
        }
        upload_face_levels(*this, context, texture, face, resolution);
    }
    return cube_map.get();
}

ReflectionCubeMapHelper::~ReflectionCubeMapHelper() {
    bool locked;
    auto* const context = engine::RendererContext::acquire(engine::Renderer::instance(), &locked);
    abort_update(context);
    if (job_running) {
        wait_for_mipmap_job();
        job_running = false;
    }
    mipmap_job.reset();
    view.reset();
    if (auto& instance = reflection_cube_map_helper(); instance.expired()) {
        instance.reset();
    }
    context->release(locked);
    source_cube_map.reset();
    brdf_lookup_texture.reset();
    cube_map.reset();
    pixel_buffer.reset();
}

void ReflectionCubeMapHelper::wait_for_mipmap_job() {
    ASSERT(mipmap_job != nullptr);
    mipmap_job->wait_until_finished();
}

void ReflectionCubeMapHelper::start_mipmap_job(std::int32_t blur_count) {
    if (job_running) {
        wait_for_mipmap_job();
        job_running = false;
    }
    if (mipmap_job == nullptr || mipmap_job->blur_count != blur_count) {
        mipmap_job.reset();
        auto* const job = new ReflectionCubeMapMipmapJob;
        job->owner = this;
        job->blur_count = blur_count;
        mipmap_job.reset(job);
    }
    job_running = true;
    mipmap_job->enqueue(engine::BackgroundJobPriority::relaxed);
}

void ReflectionCubeMapHelper::abort_update(engine::RendererContext* context) {
    if (state == ReflectionCubeMapUpdateState::wait_for_mipmap_job) {
        if (job_running) {
            wait_for_mipmap_job();
            incremental_update = false;
            job_running = false;
            state = ReflectionCubeMapUpdateState::idle;
            progress = 0;
            return;
        }
    } else if (state == ReflectionCubeMapUpdateState::wait_for_read) {
        finish_capture_read(context);
    }
    incremental_update = false;
    state = ReflectionCubeMapUpdateState::idle;
    progress = 0;
}

void ReflectionCubeMapHelper::update(engine::RendererContext* context, std::uint32_t time, ReflectionCubeMapRender const& render) {
    if (immediate_capture) {
        abort_update(context);
        if (!up_to_date) {
            for (std::int32_t face = 0; face < FACE_COUNT; ++face) {
                if (!render(*context, *this, face)) {
                    continue;
                }
                capture_face = face;
                if (!start_capture_read(context, false)) {
                    continue;
                }
                finish_capture_read(context);
            }
            start_mipmap_job(0);
            if (job_running) {
                wait_for_mipmap_job();
                job_running = false;
            }
            if (auto* const texture = upload_captured_faces(context); texture != nullptr) {
                texture->advance_texture_name();
            }
            up_to_date = true;
        }
        last_update_milliseconds = time;
        immediate_capture = false;
    }
    switch (state) {
    case ReflectionCubeMapUpdateState::idle:
        if (!incremental_update) {
            return;
        }
        if (!up_to_date) {
            progress = 0;
            state = ReflectionCubeMapUpdateState::render_face;
            return;
        }
        incremental_update = false;
        state = ReflectionCubeMapUpdateState::idle;
        progress = 0;
        return;
    case ReflectionCubeMapUpdateState::render_face:
        if (!render(*context, *this, progress)) {
            progress = progress + 1;
            if (progress != FACE_COUNT) {
                return;
            }
            progress = 0;
            state = ReflectionCubeMapUpdateState::start_mipmap_job;
            return;
        }
        state = ReflectionCubeMapUpdateState::wait_before_read;
        wait_frames = 1;
        return;
    case ReflectionCubeMapUpdateState::wait_before_read: {
        auto const waited = wait_frames;
        wait_frames = waited + 1;
        if (waited < 1) {
            return;
        }
        state = ReflectionCubeMapUpdateState::start_read;
        return;
    }
    case ReflectionCubeMapUpdateState::start_read:
        capture_face = progress;
        if (!start_capture_read(context, true)) {
            return;
        }
        state = ReflectionCubeMapUpdateState::wait_for_read;
        wait_frames = 0;
        return;
    case ReflectionCubeMapUpdateState::wait_for_read: {
        auto const waited = wait_frames;
        wait_frames = waited + 1;
        if (waited < 3) {
            return;
        }
        state = ReflectionCubeMapUpdateState::finish_read;
        return;
    }
    case ReflectionCubeMapUpdateState::finish_read:
        if (!finish_capture_read(context)) {
            return;
        }
        progress = progress + 1;
        if (progress != FACE_COUNT) {
            state = ReflectionCubeMapUpdateState::render_face;
            return;
        }
        progress = 0;
        state = ReflectionCubeMapUpdateState::start_mipmap_job;
        return;
    case ReflectionCubeMapUpdateState::start_mipmap_job:
        start_mipmap_job(0);
        state = ReflectionCubeMapUpdateState::wait_for_mipmap_job;
        return;
    case ReflectionCubeMapUpdateState::wait_for_mipmap_job:
        ASSERT(job_running);
        if (!std::atomic_ref<bool>{mipmap_job->finished}.load(std::memory_order_acquire)) {
            return;
        }
        if (job_running) {
            wait_for_mipmap_job();
            job_running = false;
        }
        progress = 0;
        state = ReflectionCubeMapUpdateState::upload_faces;
        return;
    case ReflectionCubeMapUpdateState::upload_faces: {
        auto face = progress;
        if (auto* const texture = cube_map.get(); texture != nullptr) {
            auto const size = static_cast<std::uint32_t>(resolution);
            if (size != 0) {
                upload_face_levels(*this, context, texture, face, size);
                face = progress;
            }
        }
        progress = face + 1;
        if (progress != FACE_COUNT) {
            return;
        }
        if (auto* const texture = cube_map.get(); texture != nullptr) {
            texture->advance_texture_name();
        }
        up_to_date = true;
        progress = 0;
        state = ReflectionCubeMapUpdateState::idle;
        return;
    }
    default:
        ASSERT(false);
    }
}

void ReflectionCubeMapHelper::store_face(std::uint8_t const* pixels, std::uint32_t face, std::int32_t size) {
    if (pixels == nullptr || face > 6 || resolution != size) {
        return;
    }
    auto* const destination = source_cube_map->face(static_cast<std::int32_t>(face), 0);
    auto const pixel_count = static_cast<std::uint32_t>(size) * static_cast<std::uint32_t>(size);
    if (!capability_flag) {
        std::memcpy(destination, pixels, static_cast<std::size_t>(pixel_count) * 4);
        return;
    }
    if (size == 0) {
        return;
    }
    auto remaining = pixel_count > 1 ? pixel_count : 1;
    auto* target = destination;
    auto const* source = pixels;
    while (remaining != 0) {
        auto const red = source[0];
        auto const green = source[1];
        auto const blue = source[2];
        target[0] = blue;
        target[1] = green;
        target[2] = red;
        target[3] = source[3];
        target += 4;
        source += 4;
        --remaining;
    }
}

void ReflectionCubeMapHelper::render_view(engine::RendererContext* context, engine::ViewState* view_state) const {
    engine::StereoViewSetup camera_setup;
    camera_setup.initialize_play_camera();
    auto* const setup = &camera_setup;
    engine::ViewSetupTiming const timing = {.milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds()),
                                          .sample_index = UINT8_MAX,
                                          .sample_identifier = 0};
    setup->set(has_flag(view_state->flags, engine::ViewStateFlag::similarity), &view_state->view, nullptr, nullptr, false, false, 0.0f, 1.0f, &timing);
    engine::render_view(context, view_state, view.get(), setup, false);
}

std::weak_ptr<ReflectionCubeMapHelper>& reflection_cube_map_helper() {
    static std::weak_ptr<ReflectionCubeMapHelper> helper;
    return helper;
}

std::shared_ptr<ReflectionCubeMapHelper> shared_reflection_cube_map_helper() {
    if (auto cached = reflection_cube_map_helper().lock()) {
        return cached;
    }
    auto result = std::make_shared<ReflectionCubeMapHelper>();
    if (result->initialize()) {
        reflection_cube_map_helper() = result;
        return result;
    }
    result.reset();
    return result;
}
}
