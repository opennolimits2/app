#pragma once

#include "engine/av_stream.hpp"
#include "engine/file.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"
#include "engine/semaphore.hpp"
#include "engine/sound_file.hpp"
#include "engine/thread.hpp"
#include "engine/y_cb_cr_buffer.hpp"
#include "engine/y_cb_cr_plane.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace engine {
struct RendererContext;
struct Texture;

enum class PixelFormat : std::uint8_t;

struct VideoPlane;

struct VideoFrame;
struct YCbCrBuffer;

using StripeCallback = std::function<void(YCbCrBuffer const&, std::int32_t const&, std::int32_t const&)>;

struct VideoPlane {
    std::uint8_t* data = nullptr;
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::uint64_t size = 0;

    void clear();
    template <typename Fill>
    void reshape(std::int32_t new_width, std::int32_t new_height, std::uint64_t new_size, Fill&& fill);
    bool upload(RendererContext* context, std::shared_ptr<Texture>& slot, PixelFormat format, std::int32_t bytes_per_pixel) const;
};

struct VideoFrame {
    std::array<VideoPlane, 3> planes;

    VideoFrame* release();
    void allocate_three_planes(YCbCrPlane const& luma, YCbCrPlane const& blue_difference, YCbCrPlane const& red_difference);
    void allocate_two_planes(YCbCrPlane const& luma, YCbCrPlane const& chroma);
    void allocate_rgba_plane(YCbCrPlane const& luma);

private:
    static void fill_with_zero(std::uint8_t* data, std::uint64_t size);
    static void fill_with_chroma_center(std::uint8_t* data, std::uint64_t size);
};

struct OggReaderState;

enum class VideoFrameResult : std::int32_t {
    failed = 0,
    end_of_video = 1,
    decoded = 2,
    duplicated = 3,
    skipped = 4,
};

struct OggReader {
    IntrusivePointer<File> file;
    std::unique_ptr<OggReaderState> state;
    double frame_rate = 0;
    double aspect_ratio = 0;
    std::int32_t picture_x = 0;
    std::int32_t picture_y = 0;
    std::int32_t picture_width = 0;
    std::int32_t picture_height = 0;
    std::int32_t frame_width = 0;
    std::int32_t frame_height = 0;
    std::int32_t audio_channels = 0;
    std::int32_t audio_frequency = 0;
    bool has_video = false;
    bool has_audio = false;
    bool audio_synthesis_ready = false;
    bool error = false;
    bool ready = false;
    bool state_initialized = false;
    bool waiting_for_keyframe = false;
    bool audio_finished = false;
    bool video_finished = false;

    explicit OggReader(File* source);
    OggReader(OggReader const&) = delete;
    OggReader& operator=(OggReader const&) = delete;
    ~OggReader();
    void reset();
    bool read_headers(bool decode_audio, bool decode_video);
    std::size_t pump();
    std::int32_t count_video_frames();
    VideoFrameResult read_video_frame(bool skip_output, YCbCrBuffer* output, StripeCallback const* stripe);
    std::int32_t read_audio(std::int32_t count, std::int16_t* samples);

private:
    static std::int16_t* write_pcm(float** pcm, std::int32_t channels, std::int32_t count, std::int16_t* samples);
};

enum class VideoTextureMode : std::uint8_t {
    rgba,
    luma_and_interleaved_chroma,
    luma_and_two_chroma,
};

struct OggAVStream : AVStream {
    OggAVStream(File* source, bool audio, bool video, bool flip, VideoTextureMode mode, bool external_update);
    ~OggAVStream() override;
    void name(std::string& text) override;
    bool has_video() const override;
    bool open() override;
    bool is_opened() const override;
    void close() override;
    bool start() override;
    void stop() override;
    void set_paused(bool paused_state) override;
    bool is_playing() const override;
    bool has_error() const override;
    bool is_finished() const override;
    bool is_audio_finished() const override;
    bool has_audio() const override;
    bool video_enabled() const override;
    AudioStreamFormat audio_format() override;
    double position_seconds() const override;
    std::int32_t read_audio(std::int32_t count, void* samples) override;
    VideoFrame* video_frame() override;
    void release_video_frame(VideoFrame* frame) override;
    void video_info(VideoInfo& info) override;
    NewFrameState take_new_video_frame() override;
    void update_video(float time_step) override;

    Mutex mutex;
    Semaphore wake_decoder;
    Thread decode_thread;
    OggReader reader;
    std::unique_ptr<Thread> update_thread;
    double position = 0;
    std::int32_t channels = 0;
    std::int32_t frequency = 0;
    bool video_track = false;
    bool error = false;
    bool audio_finished = false;
    bool opened = false;
    Mutex frame_mutex;
    std::array<VideoFrame, 4> frames;
    std::array<std::uint32_t, 4> frame_times = {};
    std::uint32_t playback_frame = 0;
    std::uint32_t decoded_frames = 0;
    double playback_time = 0;
    float frame_rate = 0;
    NewFrameState new_frame_state = NewFrameState::none;
    VideoTextureMode texture_mode = VideoTextureMode::rgba;
    bool playing = false;
    bool restart_pending = false;
    bool paused = false;
    bool decode_audio = false;
    bool decode_video = false;
    bool flip_vertically = false;
    bool decode_requested = false;
    bool decode_thread_alive = false;
    bool update_thread_alive = false;
    bool finished = false;
    bool decoding = false;

    void decode_loop();
    void update_loop();
    void mirror_reader_flags();
};

}
