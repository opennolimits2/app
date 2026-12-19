#pragma once

#include "engine/av_stream.hpp"
#include "engine/gui/custom_texture_set.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ogg_av_stream.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct File;
struct RendererContext;
struct SoundPlayHandle;
struct Texture;

struct VideoStreamRegistryEntry;

struct VideoStream : RefObject {
    VideoStream();
    ~VideoStream() override;

    IntrusivePointer<SoundPlayHandle> play_handle;
    VideoInfo video_info;
    std::int32_t registry_id = 0;
    bool finished = false;
    VideoTextureMode texture_mode = VideoTextureMode::luma_and_two_chroma;

    void close();
    NewFrameState update();
    void upload_frame(RendererContext* context, VideoStreamRegistryEntry* entry);
    std::int32_t open_file(engine::File* file, VideoTextureMode requested_texture_mode, bool external_update);
    void enable_audio(bool enabled);
    bool running();
    void set_audio_gain(float gain);
    double playback_position();
    void stop();
    void play(bool loop);
    void advance(float seconds);
    std::int32_t register_video_stream(VideoTextureMode texture_mode);
};

struct VideoStreamRegistryEntry {
    std::array<std::shared_ptr<Texture>, 3> textures;
    VideoStream* stream = nullptr;
    VideoTextureMode texture_mode = VideoTextureMode::luma_and_two_chroma;
    bool removed = false;
    bool playing = false;
    bool finished = false;

    VideoStreamRegistryEntry() = default;
    VideoStreamRegistryEntry(VideoStreamRegistryEntry const&) = default;
    VideoStreamRegistryEntry(VideoStreamRegistryEntry&&) = default;
    VideoStreamRegistryEntry& operator=(VideoStreamRegistryEntry const&) = default;
    VideoStreamRegistryEntry& operator=(VideoStreamRegistryEntry&&) = default;
    ~VideoStreamRegistryEntry();
    void reset();
    void upload_rgba_frame(RendererContext* context, VideoFrame const& frame);
    void upload_luma_and_chroma_pair_frame(RendererContext* context, VideoFrame const& frame);
    void upload_three_plane_frame(RendererContext* context, VideoFrame const& frame);
    void upload_blank_planar_frame(RendererContext* context, VideoTextureMode stream_texture_mode);
    static void upload_blank_rgba(RendererContext* context, Texture* texture);

private:
    static void upload_blank_plane(RendererContext* context, Texture* texture, std::size_t byte_count, std::uint8_t fill, std::int32_t pitch);
};

std::vector<VideoStreamRegistryEntry>& video_stream_registry();
void unregister_video_stream(std::int32_t identifier);
std::int32_t acquire_video_textures(RendererContext* context, std::int32_t registry_id, std::shared_ptr<Texture>* textures, bool use_current_frame);
std::shared_ptr<Texture>& blank_color_video_texture_cache();
std::shared_ptr<Texture>& blank_luma_video_texture_cache();
std::shared_ptr<Texture>& blank_chroma_video_texture_cache();
std::shared_ptr<Texture> blank_color_video_texture();
std::shared_ptr<Texture> blank_luma_video_texture();
std::shared_ptr<Texture> blank_chroma_video_texture();

Mutex& video_stream_registry_mutex();
void update_video_streams();

}

namespace engine::gui {
struct CustomTextureInfo;
}
