#include "engine/video_stream.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ogg_av_stream.hpp"
#include "engine/partial_texture.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/sound_layer.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/texture.hpp"
#include "engine/texture_creation.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace engine {

namespace {
constexpr std::uint32_t BLANK_COLOR_PIXEL = 0xff808000;

constexpr std::int32_t VIDEO_STREAM_REGISTRY_MUTEX_SPIN_COUNT = 4000;

std::shared_ptr<Texture> lazy_blank_texture(std::shared_ptr<Texture>& cache, std::uint32_t color) {
    if (cache.get() == nullptr) {
        cache = create_constant_color_texture(color, false);
    }
    return cache;
}

std::shared_ptr<Texture> blank_texture_for_plane(std::int32_t plane, std::int32_t count) {
    if (plane == 0) {
        return count >= 2 ? blank_luma_video_texture() : blank_color_video_texture();
    }
    return blank_chroma_video_texture();
}

std::int32_t acquire_registered_textures(RendererContext* context, std::uint32_t index, std::shared_ptr<Texture>* textures, bool use_current_frame) {
    auto& registry = video_stream_registry();
    if (index >= registry.size()) {
        return 0;
    }
    auto& entry = registry[index];
    if (entry.stream == nullptr) {
        return 0;
    }
    if (entry.playing) {
        entry.stream->upload_frame(context, &entry);
        entry.playing = false;
    }
    std::int32_t count = 0;
    if (entry.texture_mode == VideoTextureMode::rgba) {
        count = 1;
    } else if (entry.texture_mode == VideoTextureMode::luma_and_interleaved_chroma) {
        count = 2;
    } else if (entry.texture_mode == VideoTextureMode::luma_and_two_chroma) {
        count = 3;
    } else {
        return 0;
    }
    for (std::int32_t plane = 0; plane < count; ++plane) {
        auto const available = !entry.removed && entry.textures[static_cast<std::size_t>(plane)].get() != nullptr;
        if (use_current_frame && !available) {
            return 0;
        }
        textures[plane] = available ? entry.textures[static_cast<std::size_t>(plane)] : blank_texture_for_plane(plane, count);
    }
    return count;
}

}

std::int32_t VideoStream::register_video_stream(VideoTextureMode texture_mode) {
    auto& registry = video_stream_registry();
    video_stream_registry_mutex().acquire();
    auto const count = registry.size();
    for (std::size_t index = 0; index < count; ++index) {
        auto& entry = registry[index];
        if (entry.stream == nullptr) {
            entry.reset();
            entry.stream = this;
            entry.texture_mode = texture_mode;
            video_stream_registry_mutex().release();
            return static_cast<std::int32_t>(index + 1);
        }
    }
    registry.emplace_back();
    auto& entry = registry.back();
    entry.reset();
    entry.stream = this;
    entry.texture_mode = texture_mode;
    video_stream_registry_mutex().release();
    return static_cast<std::int32_t>(count + 1);
}

void unregister_video_stream(std::int32_t identifier) {
    if (identifier == 0) {
        return;
    }
    auto const index = static_cast<std::uint32_t>(identifier - 1);
    video_stream_registry_mutex().acquire();
    if (auto& registry = video_stream_registry(); index < registry.size()) {
        registry[index].removed = true;
    }
    video_stream_registry_mutex().release();
}

namespace {

constexpr std::int32_t MAXIMUM_VIDEO_DIMENSION = 0x1000;
constexpr TextureFlag video_texture_flags = clamped_texture_flags;
constexpr std::int32_t ALL_LEVELS = -1;

PixelFormat chroma_pair_format() {
    return core_profile_context() ? PixelFormat::rg8 : PixelFormat::luminance8_alpha8;
}

Texture* plane_texture_for(RendererContext* context, std::shared_ptr<Texture>& slot, BitmapSize const& size, PixelFormat format) {
    if (slot.get() == nullptr) {
        std::int32_t limit = 0;
        context->renderer->get_integer(RendererInteger::maximum_texture_size, &limit);
        if (limit >= size.width && limit >= size.height) {
            auto flags = video_texture_flags;
            slot = create_blank_texture(&size, format, &flags);
        }
    }
    auto* const texture = slot.get();
    if (texture == nullptr || texture->size.width != size.width || texture->size.height != size.height) {
        return nullptr;
    }
    return texture;
}

}

bool VideoPlane::upload(RendererContext* context, std::shared_ptr<Texture>& slot, PixelFormat format, std::int32_t bytes_per_pixel) const {
    BitmapSize const bitmap_size = {.width = width, .height = height};
    auto* const texture = plane_texture_for(context, slot, bitmap_size, format);
    if (texture == nullptr) {
        return false;
    }
    texture->set_pixels(context, data, width * bytes_per_pixel, 0, ALL_LEVELS);
    texture->advance_texture_name();
    return true;
}

void VideoStreamRegistryEntry::upload_rgba_frame(RendererContext* context, VideoFrame const& frame) {
    auto const& plane = frame.planes[0];
    if (plane.data == nullptr) {
        return;
    }
    BitmapSize const size = {.width = plane.width, .height = plane.height};
    auto& slot = textures[0];
    if (slot.get() == nullptr && (size.width > MAXIMUM_VIDEO_DIMENSION || size.height > MAXIMUM_VIDEO_DIMENSION)) {
        return;
    }
    auto* const texture = plane_texture_for(context, slot, size, PixelFormat::rgba8);
    if (texture == nullptr) {
        return;
    }
    texture->set_face_pixels(context, plane.data, size.width * 4, false, 0, ALL_LEVELS);
    texture->advance_texture_name();
}

void VideoStreamRegistryEntry::upload_luma_and_chroma_pair_frame(RendererContext* context, VideoFrame const& frame) {
    auto const& luma = frame.planes[0];
    auto const& chroma = frame.planes[1];
    if (luma.data == nullptr || chroma.data == nullptr) {
        return;
    }
    if (luma.width > MAXIMUM_VIDEO_DIMENSION || luma.height > MAXIMUM_VIDEO_DIMENSION || chroma.width > MAXIMUM_VIDEO_DIMENSION ||
        chroma.height > MAXIMUM_VIDEO_DIMENSION) {
        return;
    }
    if (!luma.upload(context, textures[0], luma_format(), 1)) {
        return;
    }
    chroma.upload(context, textures[1], chroma_pair_format(), 2);
}

void VideoStreamRegistryEntry::upload_three_plane_frame(RendererContext* context, VideoFrame const& frame) {
    for (auto const& plane : frame.planes) {
        if (plane.data == nullptr) {
            return;
        }
    }
    if (frame.planes[0].width > MAXIMUM_VIDEO_DIMENSION || frame.planes[0].height > MAXIMUM_VIDEO_DIMENSION) {
        return;
    }
    for (std::size_t index = 0; index < frame.planes.size(); ++index) {
        if (!frame.planes[index].upload(context, textures[index], luma_format(), 1)) {
            return;
        }
    }
}

void VideoStreamRegistryEntry::upload_blank_plane(RendererContext* context, Texture* texture, std::size_t byte_count, std::uint8_t fill, std::int32_t pitch) {
    AlignedBuffer buffer;
    if (static_cast<std::uint32_t>(byte_count) != 0) {
        buffer.data = static_cast<std::uint8_t*>(allocate_aligned_memory(byte_count));
        std::memset(buffer.data, fill, byte_count);
    }
    texture->set_pixels(context, buffer.data, pitch, 0, ALL_LEVELS);
    texture->advance_texture_name();
}

void VideoStreamRegistryEntry::upload_blank_rgba(RendererContext* context, Texture* texture) {
    auto const width = texture->size.width;
    auto const pixel_count = static_cast<std::int64_t>(texture->size.height) * width;
    std::vector<std::uint32_t> pixels;
    if (static_cast<std::uint32_t>(pixel_count) != 0) {
        pixels.assign(static_cast<std::size_t>(pixel_count), BLANK_COLOR_PIXEL);
    }
    texture->set_face_pixels(context, pixels.data(), width * 4, false, 0, ALL_LEVELS);
    texture->advance_texture_name();
}

void VideoStream::upload_frame(RendererContext* context, VideoStreamRegistryEntry* entry) {
    auto* const play_handle = this->play_handle.get();
    if (!std::atomic_ref{finished}.load(std::memory_order_acquire)) {
        if (play_handle == nullptr) {
            return;
        }
        auto* const source = play_handle->stream.get();
        if (source == nullptr) {
            return;
        }
        auto* const frame = source->video_frame();
        if (frame == nullptr) {
            return;
        }
        if (texture_mode == VideoTextureMode::luma_and_two_chroma) {
            entry->upload_three_plane_frame(context, *frame);
        } else if (texture_mode == VideoTextureMode::luma_and_interleaved_chroma) {
            entry->upload_luma_and_chroma_pair_frame(context, *frame);
        } else if (texture_mode == VideoTextureMode::rgba) {
            entry->upload_rgba_frame(context, *frame);
        }
        source->release_video_frame(frame);
        return;
    }
    if (play_handle != nullptr && SoundLayer::instance()->is_playing(play_handle)) {
        return;
    }
    if (texture_mode == VideoTextureMode::rgba) {
        if (auto* const texture = entry->textures[0].get(); texture != nullptr) {
            VideoStreamRegistryEntry::upload_blank_rgba(context, texture);
        }
    } else if (texture_mode == VideoTextureMode::luma_and_interleaved_chroma || texture_mode == VideoTextureMode::luma_and_two_chroma) {
        entry->upload_blank_planar_frame(context, texture_mode);
    }
}

void VideoStream::close() {
    if (play_handle != nullptr) {
        auto* const layer = SoundLayer::instance();
        SoundLayer* lock = nullptr;
        layer->stop(lock, play_handle.get());
        if (lock != nullptr) {
            lock->unlock();
        }
        play_handle.reset();
    }
    video_info = {};
    if (registry_id != 0) {
        unregister_video_stream(registry_id);
        registry_id = 0;
    }
    std::atomic_ref{finished}.store(false, std::memory_order_release);
    texture_mode =VideoTextureMode::luma_and_two_chroma;
}

NewFrameState VideoStream::update() {
    auto const state = play_handle->stream->take_new_video_frame();
    if (state == NewFrameState::ready) {
        std::atomic_ref{finished}.store(false, std::memory_order_release);
        return state;
    }
    if (state == NewFrameState::finished) {
        std::atomic_ref{finished}.store(true, std::memory_order_release);
        return state;
    }
    return std::atomic_ref{finished}.load(std::memory_order_acquire) ? NewFrameState::finished : NewFrameState::none;
}

VideoStream::VideoStream() = default;

VideoStream::~VideoStream() {
    close();
}

std::int32_t VideoStream::open_file(engine::File* file, VideoTextureMode requested_texture_mode, bool external_update) {
    close();
    if (file == nullptr) {
        return registry_id;
    }
    engine::IntrusivePointer<engine::OggAVStream> const created(new engine::OggAVStream(file, true, true, true, requested_texture_mode, external_update));
    play_handle = engine::SoundLayer::instance()->create_stream_handle(created.get());
    if (play_handle != nullptr) {
        created->video_info(video_info);
        texture_mode = requested_texture_mode;
        registry_id = register_video_stream(texture_mode);
    }
    return registry_id;
}

void VideoStream::enable_audio(bool enabled) {
    auto* const handle = play_handle.get();
    if (handle == nullptr) {
        return;
    }
    auto* const layer = engine::SoundLayer::instance();
    engine::SoundLayer* lock = nullptr;
    layer->set_relative(lock, handle, enabled);
    if (lock != nullptr) {
        lock->unlock();
    }
}

void VideoStream::advance(float seconds) {
    auto* const play_handle = this->play_handle.get();
    if (play_handle == nullptr) {
        return;
    }
    auto* const source = play_handle->stream.get();
    if (source == nullptr || !source->external_update) {
        return;
    }
    source->update_video(seconds);
}

void update_video_streams() {
    auto& mutex = engine::video_stream_registry_mutex();
    mutex.acquire();
    auto& registry = engine::video_stream_registry();
    for (auto remaining = registry.size(); remaining > 0; --remaining) {
        auto& entry = registry[remaining - 1];
        if (entry.removed) {
            if (remaining == registry.size()) {
                registry.pop_back();
            } else {
                entry.reset();
            }
            continue;
        }
        if (entry.stream == nullptr) {
            continue;
        }
        auto const state = entry.stream->update();
        if (state == engine::NewFrameState::finished) {
            if (!entry.finished) {
                entry.playing = true;
                entry.finished = true;
            }
        } else if (state == engine::NewFrameState::ready) {
            entry.playing = true;
            entry.finished = false;
        }
    }
    mutex.release();
}

bool VideoStream::running() {
    if (play_handle == nullptr) {
        return false;
    }
    return engine::SoundLayer::instance()->is_playing(play_handle.get());
}

void VideoStream::set_audio_gain(float gain) {
    if (play_handle == nullptr) {
        return;
    }
    engine::SoundLayer* lock = nullptr;
    engine::SoundLayer::instance()->set_gain(lock, play_handle.get(), gain);
    if (lock != nullptr) {
        lock->unlock();
    }
}

double VideoStream::playback_position() {
    if (play_handle == nullptr) {
        return 0.0;
    }
    return engine::SoundLayer::instance()->playback_position(play_handle.get());
}

void VideoStream::stop() {
    if (play_handle == nullptr) {
        return;
    }
    engine::SoundLayer* lock = nullptr;
    engine::SoundLayer::instance()->stop(lock, play_handle.get());
    if (lock != nullptr) {
        lock->unlock();
    }
}

void VideoStream::play(bool loop) {
    if (play_handle == nullptr) {
        return;
    }
    engine::SoundLayer* lock = nullptr;
    engine::SoundLayer::instance()->play(lock, play_handle.get(), loop);
    if (lock != nullptr) {
        lock->unlock();
    }
}

}

namespace engine {

std::shared_ptr<Texture> blank_color_video_texture() {
    return lazy_blank_texture(blank_color_video_texture_cache(), 0xff808000);
}

std::shared_ptr<Texture> blank_luma_video_texture() {
    return lazy_blank_texture(blank_luma_video_texture_cache(), 0xff000000);
}

std::shared_ptr<Texture> blank_chroma_video_texture() {
    return lazy_blank_texture(blank_chroma_video_texture_cache(), 0xff808080);
}

std::int32_t acquire_video_textures(RendererContext* context, std::int32_t registry_id, std::shared_ptr<Texture>* textures, bool use_current_frame) {
    if (registry_id == 0) {
        return 0;
    }
    auto& mutex = video_stream_registry_mutex();
    mutex.acquire();
    auto const count = acquire_registered_textures(context, static_cast<std::uint32_t>(registry_id) - 1, textures, use_current_frame);
    mutex.release();
    return count;
}

std::shared_ptr<Texture>& blank_color_video_texture_cache() {
    static std::shared_ptr<Texture> texture;
    return texture;
}

std::shared_ptr<Texture>& blank_luma_video_texture_cache() {
    static std::shared_ptr<Texture> texture;
    return texture;
}

std::shared_ptr<Texture>& blank_chroma_video_texture_cache() {
    static std::shared_ptr<Texture> texture;
    return texture;
}

std::vector<VideoStreamRegistryEntry>& video_stream_registry() {
    static std::vector<VideoStreamRegistryEntry> registry;
    return registry;
}

Mutex& video_stream_registry_mutex() {
    static Mutex mutex(VIDEO_STREAM_REGISTRY_MUTEX_SPIN_COUNT);
    return mutex;
}

}
