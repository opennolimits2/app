#pragma once

#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {

struct VideoFrame;

enum class NewFrameState : std::uint8_t {
    none = 0,
    ready = 1,
    finished = 2,
};

struct AudioStreamFormat {
    std::uint32_t frequency = 0;
    std::uint8_t bits = 0;
    std::uint8_t channels = 0;
};

struct VideoInfo {
    std::int32_t picture_x = 0;
    std::int32_t picture_y = 0;
    std::int32_t picture_width = 0;
    std::int32_t picture_height = 0;
    double aspect_ratio = 0;
};

struct AVStream : RefObject {
    explicit AVStream(bool updated_externally);

    virtual void name(std::string& text) = 0;
    virtual bool has_video() const = 0;
    virtual bool open() = 0;
    virtual bool is_opened() const = 0;
    virtual void close() = 0;
    virtual bool start() = 0;
    virtual void stop() = 0;
    virtual void set_paused(bool paused) = 0;
    virtual bool is_playing() const = 0;
    virtual bool has_error() const = 0;
    virtual bool is_finished() const = 0;
    virtual bool is_audio_finished() const = 0;
    virtual bool has_audio() const = 0;
    virtual bool video_enabled() const = 0;
    virtual AudioStreamFormat audio_format() = 0;
    virtual double position_seconds() const = 0;
    virtual std::int32_t read_audio(std::int32_t count, void* buffer) = 0;
    virtual VideoFrame* video_frame() = 0;
    virtual void release_video_frame(VideoFrame* frame) = 0;
    virtual void video_info(VideoInfo& info) = 0;
    virtual NewFrameState take_new_video_frame() = 0;
    virtual void update_video(float time_step) = 0;

    bool external_update = false;
    bool low_latency = false;
};

}
