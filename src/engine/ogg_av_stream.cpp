#include "engine/ogg_av_stream.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/console_front_end.hpp"
#include "engine/fatal_exception.hpp"
#include "engine/frame_stripe_copier.hpp"
#include "engine/renderer.hpp"
#include "engine/sound_layer_impl.hpp"
#include "engine/system.hpp"
#include "engine/video_stream.hpp"
#include "engine/y_cb_cr_buffer.hpp"
#include "engine/y_cb_cr_plane.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>

namespace engine {

namespace {
constexpr std::uint32_t RESUME_FRAMES_AHEAD = 11;
constexpr std::int32_t NO_SLOT = -1;

template <typename Value>
Value load_acquire(Value& value) {
    return std::atomic_ref<Value>{value}.load(std::memory_order_acquire);
}

template <typename Value>
void store_release(Value& value, Value replacement) {
    std::atomic_ref<Value>{value}.store(replacement, std::memory_order_release);
}

}

template <typename Fill>
void VideoPlane::reshape(std::int32_t new_width, std::int32_t new_height, std::uint64_t new_size, Fill&& fill) {
    if (width == new_width && height == new_height && size == new_size) {
        return;
    }
    clear();
    if (new_width < 1 || new_height < 1) {
        return;
    }
    data = static_cast<std::uint8_t*>(allocate_aligned_elements(16, 1, new_size));
    width = new_width;
    height = new_height;
    size = new_size;
    fill(data, new_size);
}

void VideoFrame::allocate_three_planes(YCbCrPlane const& luma, YCbCrPlane const& blue_difference, YCbCrPlane const& red_difference) {
    planes[0].reshape(luma.width, luma.height, luma.area(), fill_with_zero);
    planes[1].reshape(blue_difference.width, blue_difference.height, blue_difference.area(), fill_with_chroma_center);
    planes[2].reshape(red_difference.width, red_difference.height, red_difference.area(), fill_with_chroma_center);
}

void VideoFrame::allocate_two_planes(YCbCrPlane const& luma, YCbCrPlane const& chroma) {
    planes[2].clear();
    planes[0].reshape(luma.width, luma.height, luma.area(), fill_with_zero);
    planes[1].reshape(chroma.width, chroma.height, chroma.area() * 2, fill_with_chroma_center);
}

void VideoFrame::allocate_rgba_plane(YCbCrPlane const& luma) {
    planes[1].clear();
    planes[2].clear();
    planes[0].reshape(luma.width, luma.height, luma.area() * 4, [](std::uint8_t* data, std::uint64_t size) {
        auto* const pixels = reinterpret_cast<std::uint32_t*>(data);
        std::fill(pixels, pixels + size / sizeof(std::uint32_t), 0xff808000);
    });
}

OggAVStream::OggAVStream(File* source, bool audio, bool video, bool flip, VideoTextureMode mode, bool external_update)
    : AVStream(external_update), wake_decoder(1, 0), reader(source) {
    texture_mode = mode;
    decode_audio = audio;
    decode_video = video;
    flip_vertically = flip;
    decode_thread.set_function(std::bind(&OggAVStream::decode_loop, this));
    store_release<bool>(decode_thread_alive, true);
    decode_thread.start();
    if (!external_update) {
        update_thread = std::make_unique<Thread>(std::bind(&OggAVStream::update_loop, this));
        update_thread->set_priority(ThreadPriority::high);
        store_release<bool>(update_thread_alive, true);
        update_thread->start();
    }
    mutex.lock();
    mirror_reader_flags();
    mutex.unlock();
}

OggAVStream::~OggAVStream() {
    mutex.lock();
    if (load_acquire(playing)) {
        stop();
    }
    if (reader.ready) {
        close();
    }
    mirror_reader_flags();
    mutex.unlock();
    if (update_thread != nullptr) {
        store_release<bool>(update_thread_alive, false);
        update_thread->join();
        update_thread.reset();
    }
    store_release<bool>(decode_thread_alive, false);
    wake_decoder.post();
    decode_thread.join();
    frame_mutex.lock();
    frame_times = {};
    for (auto& frame : frames) {
        frame.release();
    }
    frame_mutex.unlock();
}

void OggAVStream::mirror_reader_flags() {
    error = reader.error;
    audio_finished = reader.audio_finished;
}

void OggAVStream::name(std::string& text) {
    mutex.lock();
    reader.file->path().get_text(text);
    mutex.unlock();
}

bool OggAVStream::has_video() const {
    return decoding;
}

bool OggAVStream::open() {
    mutex.lock();
    auto succeeded = false;
    if (!reader.ready && reader.read_headers(decode_audio, decode_video)) {
        store_release(channels, reader.audio_channels);
        store_release(frequency, reader.audio_frequency);
        store_release(video_track, reader.has_video);
        store_release(position, 0.0);
        succeeded = true;
    }
    store_release<bool>(opened, succeeded);
    mirror_reader_flags();
    mutex.unlock();
    return succeeded;
}

bool OggAVStream::is_opened() const {
    return opened;
}

void OggAVStream::close() {
    mutex.lock();
    if (reader.ready) {
        if (load_acquire(playing)) {
            stop();
        }
        reader.reset();
    }
    store_release<std::int32_t>(channels, 0);
    store_release<std::int32_t>(frequency, 0);
    store_release<bool>(video_track, false);
    store_release<bool>(opened, false);
    store_release(position, 0.0);
    mirror_reader_flags();
    mutex.unlock();
}

bool OggAVStream::start() {
    mutex.lock();
    auto started = false;
    if (reader.ready && !load_acquire(playing)) {
        if (restart_pending) {
            close();
            open();
            restart_pending = false;
        }
        if (reader.ready) {
            store_release<bool>(playing, true);
            frame_mutex.lock();
            frame_times = {};
            playback_frame = 0;
            decoded_frames = std::numeric_limits<std::uint32_t>::max();
            playback_time = 0;
            frame_rate = 0;
            new_frame_state = NewFrameState::none;
            frame_mutex.unlock();
            store_release(position, 0.0);
            if (video_enabled()) {
                store_release<bool>(decode_requested, true);
                wake_decoder.post();
            }
            started = true;
        }
    }
    mirror_reader_flags();
    mutex.unlock();
    return started;
}

void OggAVStream::stop() {
    mutex.lock();
    if (reader.ready && load_acquire(playing)) {
        if (video_enabled()) {
            store_release<bool>(decode_requested, false);
        }
        frame_mutex.lock();
        frame_rate = 0;
        frame_mutex.unlock();
        store_release<bool>(finished, false);
        store_release<bool>(playing, false);
        restart_pending = true;
    }
    mirror_reader_flags();
    mutex.unlock();
}

void OggAVStream::set_paused(bool paused_state) {
    mutex.lock();
    paused = paused_state;
    mutex.unlock();
}

bool OggAVStream::is_playing() const {
    return playing;
}

bool OggAVStream::has_error() const {
    return error;
}

bool OggAVStream::is_finished() const {
    if (channels != 0 && !audio_finished) {
        return false;
    }
    if (!video_track) {
        return true;
    }
    return finished;
}

bool OggAVStream::is_audio_finished() const {
    if (channels == 0) {
        return true;
    }
    return audio_finished;
}

bool OggAVStream::has_audio() const {
    return channels > 0;
}

bool OggAVStream::video_enabled() const {
    return video_track;
}

AudioStreamFormat OggAVStream::audio_format() {
    mutex.lock();
    auto const audio_channels = channels;
    auto const audio_frequency = frequency;
    mutex.unlock();
    return {.frequency = static_cast<std::uint32_t>(audio_frequency),
            .bits = static_cast<std::uint8_t>(audio_channels > 0 ? 16 : 0),
            .channels = static_cast<std::uint8_t>(audio_channels)};
}

double OggAVStream::position_seconds() const {
    return position;
}

std::int32_t OggAVStream::read_audio(std::int32_t count, void* samples) {
    if (count == 0) {
        return 0;
    }
    mutex.lock();
    std::int32_t produced = 0;
    if (!reader.audio_finished) {
        produced = reader.read_audio(count, static_cast<std::int16_t*>(samples));
    }
    mirror_reader_flags();
    mutex.unlock();
    return produced;
}

VideoFrame* OggAVStream::video_frame() {
    frame_mutex.lock();
    auto best = NO_SLOT;
    std::uint32_t best_distance = 0;
    for (std::int32_t index = 0; index < 4; ++index) {
        auto& time = frame_times[static_cast<std::size_t>(index)];
        if (time == 0 || playback_frame < time) {
            continue;
        }
        auto const distance = playback_frame - time;
        if (best == NO_SLOT) {
            best = index;
            best_distance = distance;
            continue;
        }
        if (distance < best_distance) {
            frame_times[static_cast<std::size_t>(best)] = 0;
            best = index;
            best_distance = distance;
            continue;
        }
        time = 0;
    }
    frame_mutex.unlock();
    if (best == NO_SLOT) {
        return nullptr;
    }
    return &frames[static_cast<std::size_t>(best)];
}

void OggAVStream::release_video_frame(VideoFrame* frame) {
    if (frame == nullptr) {
        return;
    }
    frame_mutex.lock();
    for (std::size_t index = 0; index < frames.size(); ++index) {
        if (&frames[index] == frame) {
            frame_times[index] = 0;
            break;
        }
    }
    frame_mutex.unlock();
}

void OggAVStream::video_info(VideoInfo& info) {
    mutex.lock();
    info.picture_x = reader.picture_x;
    info.picture_y = reader.picture_y;
    info.picture_width = reader.picture_width;
    info.picture_height = reader.picture_height;
    info.aspect_ratio = reader.aspect_ratio;
    mutex.unlock();
}

NewFrameState OggAVStream::take_new_video_frame() {
    frame_mutex.lock();
    auto const state = new_frame_state;
    new_frame_state = NewFrameState::none;
    frame_mutex.unlock();
    return state;
}

void OggAVStream::update_video(float time_step) {
    if (load_acquire(finished)) {
        return;
    }
    frame_mutex.lock();
    auto time = playback_time;
    if (frame_rate == 0.0f) {
        frame_mutex.unlock();
        position = time;
        return;
    }
    time += static_cast<double>(time_step);
    playback_time = time;
    auto const scaled = std::ceil(time * static_cast<double>(frame_rate));
    if (!(scaled > 0.0)) {
        playback_frame = 0;
    } else if (scaled >= static_cast<double>(std::numeric_limits<std::uint32_t>::max())) {
        playback_frame = std::numeric_limits<std::uint32_t>::max();
    } else {
        playback_frame = static_cast<std::uint32_t>(scaled);
    }
    auto const frame = playback_frame;
    if (decoded_frames < frame) {
        playback_time = static_cast<double>(static_cast<float>(decoded_frames) / frame_rate);
        new_frame_state = NewFrameState::finished;
        store_release<bool>(finished, true);
    } else if (new_frame_state == NewFrameState::none) {
        auto const ready = std::any_of(frame_times.begin(), frame_times.end(), [frame](std::uint32_t value) { return value != 0 && value <= frame; });
        if (!ready) {
            frame_mutex.unlock();
            position = time;
            return;
        }
        new_frame_state = NewFrameState::ready;
    } else if (new_frame_state != NewFrameState::ready) {
        frame_mutex.unlock();
        position = time;
        return;
    }
    frame_mutex.unlock();
    position = time;
    if (!external_update) {
        if (is_main_thread()) {
            auto expected = 0;
            std::atomic_ref{engine::Renderer::pending_frames}.compare_exchange_strong(expected, 1, std::memory_order_relaxed);
        } else {
            NativeConsoleCommand command;
            command.post();
        }
    }
}

void OggAVStream::decode_loop() {
    while (true) {
        if (fatal_shutdown_started() != 0) {
            wait_for_sound_frame();
        }
        wake_decoder.wait();
        if (!load_acquire(decode_thread_alive)) {
            return;
        }
        std::uint32_t last = 0;
        auto keyframe_needed = false;
        auto session_frame_rate = 0.0f;
        auto const first_free_slot = [this] {
            for (std::int32_t index = 0; index < 4; ++index) {
                if (frame_times[static_cast<std::size_t>(index)] == 0) {
                    return index;
                }
            }
            return NO_SLOT;
        };
        while (load_acquire(decode_requested)) {
            frame_mutex.lock();
            auto slot = first_free_slot();
            auto sleeping = false;
            auto buffer_full = false;
            if (slot == NO_SLOT) {
                auto const limit = last + 5;
                auto const current = playback_frame;
                auto const stream_finished = load_acquire(finished);
                frame_mutex.unlock();
                buffer_full = true;
                if (current <= limit && !stream_finished) {
                    sleeping = true;
                    System::sleep(1);
                    buffer_full = false;
                    while (load_acquire(decode_requested)) {
                        frame_mutex.lock();
                        slot = first_free_slot();
                        auto const rescanned_current = playback_frame;
                        auto const rescanned_finished = load_acquire(finished);
                        frame_mutex.unlock();
                        if (slot != NO_SLOT) {
                            break;
                        }
                        if (!(rescanned_current <= limit && !rescanned_finished)) {
                            buffer_full = true;
                            break;
                        }
                        System::sleep(1);
                    }
                }
            } else {
                frame_mutex.unlock();
            }
            if (!load_acquire(decode_requested)) {
                break;
            }
            mutex.lock();
            decoding = true;
            mirror_reader_flags();
            if (reader.video_finished) {
                decoding = false;
                mutex.unlock();
                frame_mutex.lock();
                decoded_frames = last;
                frame_mutex.unlock();
                break;
            }
            keyframe_needed = buffer_full || keyframe_needed;
            auto const started = System::profiling_clock_nanoseconds();
            auto* const target = slot == NO_SLOT ? nullptr : &frames[static_cast<std::size_t>(slot)];
            StripeCallback callback;
            if (target != nullptr) {
                callback = FrameStripeCopier{.frame = target, .stream = this};
            }
            auto const status = reader.read_video_frame(keyframe_needed, nullptr, target == nullptr ? nullptr : &callback);
            if (session_frame_rate == 0.0f) {
                session_frame_rate = static_cast<float>(reader.frame_rate);
            }
            if (status <= VideoFrameResult::end_of_video) {
                decoding = false;
                mutex.unlock();
                add_sound_update_microseconds(System::nanoseconds_to_microseconds(System::profiling_clock_nanoseconds() - started));
                frame_mutex.lock();
                decoded_frames = last;
                frame_mutex.unlock();
                break;
            }
            auto const next = last + 1;
            decoding = false;
            mutex.unlock();
            add_sound_update_microseconds(System::nanoseconds_to_microseconds(System::profiling_clock_nanoseconds() - started));
            frame_mutex.lock();
            if (status == VideoFrameResult::decoded) {
                if (slot != NO_SLOT) {
                    frame_times[static_cast<std::size_t>(slot)] = next;
                }
                if (frame_rate == 0.0f) {
                    frame_rate = session_frame_rate;
                }
                keyframe_needed = (playback_frame > last + RESUME_FRAMES_AHEAD) || keyframe_needed;
            } else {
                keyframe_needed = (playback_frame > last + RESUME_FRAMES_AHEAD) && keyframe_needed;
            }
            frame_mutex.unlock();
            if (!sleeping) {
                System::sleep(1);
            }
            last = next;
        }
    }
}

void OggAVStream::update_loop() {
    auto previous = static_cast<std::uint32_t>(System::milliseconds());
    while (update_thread_alive) {
        auto const now = static_cast<std::uint32_t>(System::milliseconds());
        auto const elapsed = now - previous;
        if (elapsed != 0) {
            update_video(static_cast<float>(elapsed) * 0.001f);
            previous = now;
        }
        System::sleep(4);
    }
}
}
