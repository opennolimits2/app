#pragma once

#include "engine/background_job.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/encode_job.hpp"
#include "nolimits/main.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
struct VideoExportInterface {
    std::unique_ptr<std::uint32_t[]> first_field_pixels;
    std::unique_ptr<std::uint32_t[]> second_field_pixels;
    std::string error_text;
    engine::IntrusivePointer<engine::File> file;
    engine::FilePath path;
    FrameFormat frame_format;
    bool aborted;
    std::array<std::int16_t, 0x15888> audio_samples;
    std::int32_t buffered_audio_samples;
    std::int32_t flushed_audio_samples;
    std::deque<engine::IntrusivePointer<EncodeJob>> encode_queue;
    std::vector<engine::IntrusivePointer<EncodeJob>> idle_jobs;
    std::int32_t maximum_queued_frames;
    double frame_time_factor;
    std::array<std::int32_t, 30> frame_times;
    std::int32_t frame_time_index;
    std::int32_t frame_time_count;
    std::int32_t width;
    std::int32_t height;
    std::int32_t frame_rate_index;
    VideoInterlaceMode interlace_mode;
    float frame_rate;
    float jpeg_quality;
    std::int32_t frame_rate_numerator;
    std::int32_t frame_rate_denominator;
    bool second_field_pending;
    bool frame_requested;
    bool swapped_channels;

    VideoExportInterface(FrameFormat frame_format_type, float quality);
    virtual ~VideoExportInterface();
    virtual bool adjust_size(std::int32_t* frame_width, std::int32_t* frame_height, VideoInterlaceMode interlaced) const = 0;
    virtual std::uint32_t audio_frequency() const;
    virtual bool swapped_channels_for(bool swapped) const;
    virtual void finish() = 0;
    virtual char const* extension() const = 0;
    virtual bool begin(engine::FilePath const* file_path, std::int32_t frame_width, std::int32_t frame_height, std::int32_t frame_rate_choice,
                       VideoInterlaceMode interlaced, float aspect, bool swapped) = 0;
    virtual bool is_open() const;
    virtual std::string const& error() const;
    virtual VideoExportFrame next_frame();
    virtual void commit_frame();
    virtual std::int32_t frame_width() const;
    virtual std::int32_t frame_height() const;
    virtual float frames_per_second() const;
    virtual std::int32_t frame_rate_rate() const;
    virtual std::int32_t frame_rate_scale() const;
    virtual void write_audio() = 0;
    virtual std::int32_t recorded_frame_count() const = 0;
    virtual void write_frame_data(engine::File* output, std::vector<std::uint8_t> const* data) = 0;
    bool open_file(engine::FilePath const* file_path, std::int32_t required_disk_space, std::int32_t frame_width, std::int32_t frame_height,
                   std::int32_t frame_rate_choice, VideoInterlaceMode interlaced, bool swapped);
    void queue_frame();
    void drain_queue(bool force, std::int32_t passes);
};
}
