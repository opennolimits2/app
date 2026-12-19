#include "nolimits/video_export_interface.hpp"

#include "engine/engine_option.hpp"
#include "engine/file_system.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/system.hpp"
#include "nolimits/encode_job.hpp"
#include "nolimits/video_export_encoder.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>

namespace nolimits {
namespace {
constexpr std::int32_t engine_thread_limit_option = 1;

constexpr std::int32_t MAXIMUM_QUEUE_LIMIT = 12;

constexpr std::int32_t FRAME_TIME_CAPACITY = 30;

constexpr std::int32_t AUDIO_SAMPLES_PER_SECOND = 0xac44;

constexpr std::int32_t AUDIO_BUFFER_CAPACITY = 0xac45;

constexpr float INITIAL_FRAME_RATE = 15.0f;

constexpr std::int32_t DEFAULT_FRAME_RATE_NUMERATOR = 15;

constexpr std::int32_t DEFAULT_FRAME_RATE_DENOMINATOR = 1;

constexpr std::size_t FRAME_RATE_CHOICE_COUNT = 9;

constexpr std::array<float, FRAME_RATE_CHOICE_COUNT> FRAME_RATES = {24.0f, 25.0f, 29.97003f, 30.0f, 48.0f, 50.0f, 60.0f, 23.976025f, 59.94006f};

constexpr std::array<std::int32_t, FRAME_RATE_CHOICE_COUNT> FRAME_RATE_NUMERATORS = {24, 25, 30000, 30, 48, 50, 60, 24000, 60000};

constexpr std::array<std::int32_t, FRAME_RATE_CHOICE_COUNT> FRAME_RATE_DENOMINATORS = {1, 1, 1001, 1, 1, 1, 1, 1001, 1001};
}

VideoExportInterface::VideoExportInterface(FrameFormat frame_format_type, float quality) {
    frame_format = frame_format_type;
    aborted = false;
    buffered_audio_samples = 0;
    flushed_audio_samples = 0;
    frame_time_factor = 0.0;
    frame_time_count = 0;
    width = 0;
    height = 0;
    frame_rate_index = 0;
    jpeg_quality = quality;
    second_field_pending = false;
    frame_requested = false;
    swapped_channels = false;
    frame_time_index = 0;
    frame_rate = INITIAL_FRAME_RATE;
    frame_rate_numerator = DEFAULT_FRAME_RATE_NUMERATOR;
    frame_rate_denominator = DEFAULT_FRAME_RATE_DENOMINATOR;
    interlace_mode = VideoInterlaceMode::progressive;
    auto const processors = static_cast<std::int32_t>(engine::System::processor_information(engine::ProcessorInformation::logical_processor_count));
    maximum_queued_frames = (processors > 2 ? processors : 2) - 1;
    auto const engine_limit = engine::engine_value(engine_thread_limit_option);
    maximum_queued_frames = engine_limit < maximum_queued_frames ? engine_limit : maximum_queued_frames;
    auto const queue_limit = MAXIMUM_QUEUE_LIMIT;
    maximum_queued_frames = maximum_queued_frames > queue_limit ? queue_limit : maximum_queued_frames;
    error_text.assign("Unknown error");
    frame_time_index = 0;
    frame_time_count = 0;
    frame_time_factor = 0.0;
}

VideoExportInterface::~VideoExportInterface() {
    if (file != nullptr) {
        file->close();
        auto released = std::move(file);
        width = 0;
        height = 0;
        buffered_audio_samples = 0;
        flushed_audio_samples = 0;
        frame_rate_index = 0;
        frame_rate = INITIAL_FRAME_RATE;
        aborted = false;
        second_field_pending = false;
        frame_requested = false;
    }
}

std::uint32_t VideoExportInterface::audio_frequency() const {
    return 44100;
}

bool VideoExportInterface::swapped_channels_for(bool channels) const {
    return channels;
}

bool VideoExportInterface::open_file(engine::FilePath const* file_path, std::int32_t required_disk_space, std::int32_t frame_width,
                                       std::int32_t frame_height, std::int32_t frame_rate_choice, VideoInterlaceMode interlaced,
                                       bool swapped) {
    if (file != nullptr) {
        file->close();
        {
            auto released = std::move(file);
        }
        width = 0;
        height = 0;
        buffered_audio_samples = 0;
        flushed_audio_samples = 0;
        frame_rate_index = 0;
        frame_rate = INITIAL_FRAME_RATE;
        aborted = false;
    }
    second_field_pending = false;
    frame_requested = false;
    swapped_channels = swapped;
    first_field_pixels.reset();
    second_field_pixels.reset();
    file_path->get_directory(path);
    if (frame_width < 1 || frame_height <= 0) {
        error_text.assign("Invalid resolution");
        return file != nullptr;
    }
    {
        auto opened = engine::open_normal_file(*file_path);
        file = std::move(opened);
    }
    if (!file->open_for_writing()) {
        error_text = engine::System::take_last_error();
        if (file == nullptr) {
            return false;
        }
        auto released = std::move(file);
        if (file == nullptr) {
            return false;
        }
    } else {
        if (engine::System::free_disk_space(path) < static_cast<std::int64_t>(required_disk_space)) {
            file->close();
            {
                auto released = std::move(file);
            }
            engine::System::remove_file(*file_path);
            error_text.assign("Not enough diskspace");
        }
        if (file == nullptr) {
            return false;
        }
    }
    frame_rate_index = frame_rate_choice;
    interlace_mode = interlaced;
    auto const choice = static_cast<std::uint32_t>(frame_rate_choice - 1);
    if (choice <= FRAME_RATE_CHOICE_COUNT - 1) {
        frame_rate = FRAME_RATES[choice];
        frame_rate_numerator = FRAME_RATE_NUMERATORS[choice];
        frame_rate_denominator = FRAME_RATE_DENOMINATORS[choice];
    } else {
        frame_rate = 15.0f;
        frame_rate_numerator = DEFAULT_FRAME_RATE_NUMERATOR;
        frame_rate_denominator = DEFAULT_FRAME_RATE_DENOMINATOR;
    }
    auto const pixel_count = frame_height * frame_width;
    first_field_pixels = std::make_unique_for_overwrite<std::uint32_t[]>(static_cast<std::size_t>(pixel_count));
    if (interlaced != VideoInterlaceMode::progressive) {
        second_field_pixels = std::make_unique_for_overwrite<std::uint32_t[]>(static_cast<std::size_t>(pixel_count));
    }
    width = frame_width;
    height = frame_height;
    return file != nullptr;
}

VideoExportFrame VideoExportInterface::next_frame() {
    VideoExportFrame frame;
    frame.pixels = nullptr;
    frame.samples = nullptr;
    frame.sample_count = 0;
    if (file == nullptr || aborted) {
        return frame;
    }
    frame.pixels = interlace_mode == VideoInterlaceMode::progressive ? first_field_pixels.get() : second_field_pixels.get();
    frame_requested = true;
    auto const recorded_frames = recorded_frame_count();
    auto const expected_samples = static_cast<float>(recorded_frames * AUDIO_SAMPLES_PER_SECOND + AUDIO_SAMPLES_PER_SECOND);
    auto const frames_per_second_value = frames_per_second();
    auto const target_samples = static_cast<std::int32_t>(std::ceil(expected_samples / frames_per_second_value));
    auto buffered = buffered_audio_samples;
    auto const missing = target_samples - (flushed_audio_samples + buffered);
    if (missing <= 0) {
        frame.samples = nullptr;
        frame.sample_count = 0;
        return frame;
    }
    auto needed = missing;
    auto filled = buffered + needed;
    if (filled >= AUDIO_BUFFER_CAPACITY) {
        if (buffered >= 1) {
            write_audio();
            buffered = buffered_audio_samples;
        }
        needed = needed < AUDIO_SAMPLES_PER_SECOND ? needed : AUDIO_SAMPLES_PER_SECOND;
        filled = buffered + needed;
    }
    frame.samples = audio_samples.data() + static_cast<std::ptrdiff_t>(buffered) * 2;
    buffered_audio_samples = filled;
    frame.sample_count = needed;
    return frame;
}

void VideoExportInterface::commit_frame() {
    if (file == nullptr || !frame_requested) {
        return;
    }
    auto const mode = interlace_mode;
    auto const frame_width_value = frame_width();
    auto const frame_height_value = frame_height();
    if (mode == VideoInterlaceMode::progressive) {
        queue_frame();
        return;
    }
    auto* const destination = first_field_pixels.get();
    auto const* const source = second_field_pixels.get();
    auto const copy_rows = [&](std::int64_t first_row) {
        auto const row_count = static_cast<std::int64_t>(frame_height_value);
        auto const step = static_cast<std::int64_t>(frame_width_value) * 2;
        auto offset = first_row * static_cast<std::int64_t>(frame_width_value);
        for (auto row = first_row; static_cast<std::uint64_t>(row) < static_cast<std::uint64_t>(row_count); row += 2) {
            std::copy_n(source + offset, frame_width_value, destination + offset);
            offset += step;
        }
    };
    if (interlace_mode == VideoInterlaceMode::upper_field_first) {
        if (second_field_pending) {
            if (frame_height_value >= 2) {
                copy_rows(1);
            }
        } else if (frame_height_value >= 1) {
            copy_rows(0);
        }
    } else if (interlace_mode == VideoInterlaceMode::lower_field_first) {
        if (second_field_pending) {
            if (frame_height_value >= 1) {
                copy_rows(0);
            }
        } else if (frame_height_value >= 2) {
            copy_rows(1);
        }
    }
    if (!second_field_pending) {
        second_field_pending = true;
        return;
    }
    queue_frame();
    second_field_pending = !second_field_pending;
}

void VideoExportInterface::queue_frame() {
    if (!(encode_queue.size() < static_cast<std::size_t>(static_cast<std::int64_t>(maximum_queued_frames)))) {
        drain_queue(true, 1);
    }
    auto reference = [&] {
        if (idle_jobs.empty()) {
            return engine::IntrusivePointer<EncodeJob>{new EncodeJob};
        }
        auto taken = idle_jobs.back();
        idle_jobs.pop_back();
        return taken;
    }();
    auto* const job = reference.get();
    auto* const source = first_field_pixels.get();
    auto const frame_width_value = frame_width();
    auto const frame_height_value = frame_height();
    auto const swapped = swapped_channels;
    auto const format = frame_format;
    auto const quality = jpeg_quality;
    auto const interlace = interlace_mode;
    if (job->pixels == nullptr || frame_width_value != job->width || frame_height_value != job->height) {
        job->pixels.reset();
        if (frame_width_value != 0 && frame_height_value != 0) {
            job->pixels = std::make_unique_for_overwrite<std::uint32_t[]>(static_cast<std::size_t>(frame_height_value * frame_width_value));
        }
        job->width = frame_width_value;
        job->height = frame_height_value;
    }
    auto* const destination = job->pixels.get();
    job->swapped_channels = swapped;
    job->frame_format = format;
    job->jpeg_quality = quality;
    job->interlace_mode = interlace;
    if (source != nullptr && destination != nullptr) {
        auto const byte_count = static_cast<std::size_t>(frame_height_value * frame_width_value) * 4;
        std::memcpy(destination, source, byte_count);
    }
    encode_queue.push_back(reference);
    job->enqueue(engine::BackgroundJobPriority::relaxed);
}

void VideoExportInterface::drain_queue(bool force, std::int32_t passes) {
    if (encode_queue.size() == 0) {
        return;
    }
    auto const last_pass = (passes > 1 ? passes : 1) - 1;
    std::int32_t pass = 0;
    while (true) {
        auto* const job = encode_queue.front().get();
        if (!force) {
            if ((std::atomic_ref{job->finished}.load(std::memory_order_acquire) & 1) == 0) {
                return;
            }
        }
        auto const started = engine::System::milliseconds();
        job->wait_until_finished();
        write_frame_data(file.get(), &job->encoded);
        idle_jobs.push_back(engine::IntrusivePointer<EncodeJob>::retained(job));
        encode_queue.pop_front();
        if (force) {
            auto const elapsed = static_cast<std::uint32_t>(engine::System::milliseconds()) - static_cast<std::uint32_t>(started);
            auto const next_index = frame_time_index + 1;
            frame_time_index = next_index == FRAME_TIME_CAPACITY ? 0 : next_index;
            frame_times[static_cast<std::size_t>(frame_time_index)] = static_cast<std::int32_t>(elapsed);
            auto const count = frame_time_count;
            auto index = static_cast<std::int64_t>(frame_time_index);
            std::uint32_t sum = 0;
            std::int32_t remaining = 0;
            auto averaged = false;
            if (count < FRAME_TIME_CAPACITY) {
                auto const incremented = static_cast<std::uint32_t>(count) + 1u;
                frame_time_count = static_cast<std::int32_t>(incremented);
                frame_time_factor = 1.0 / static_cast<double>(static_cast<std::int32_t>(incremented));
                if (incremented == 0u) {
                    engine::throw_runtime_exception("averager: no value added yet");
                }
                sum = static_cast<std::uint32_t>(frame_times[static_cast<std::size_t>(index)]);
                averaged = count >= 1;
                remaining = static_cast<std::int32_t>(incremented);
            } else {
                sum = static_cast<std::uint32_t>(frame_times[static_cast<std::size_t>(index)]);
                averaged = true;
                remaining = count;
            }
            if (averaged) {
                remaining -= 1;
                auto step_index = static_cast<std::int32_t>(index);
                do {
                    step_index += step_index < 1 ? FRAME_TIME_CAPACITY - 1 : -1;
                    sum += static_cast<std::uint32_t>(frame_times[static_cast<std::size_t>(step_index)]);
                    remaining -= 1;
                } while (remaining != 0);
                sum = static_cast<std::uint32_t>(frame_time_factor * static_cast<double>(sum));
            }
            if (sum > elapsed) {
                engine::System::sleep(sum - elapsed);
            }
        }
        if (pass == last_pass) {
            return;
        }
        force = false;
        pass += 1;
        if (encode_queue.size() == 0) {
            return;
        }
    }
}

bool VideoExportInterface::is_open() const {
    return file != nullptr;
}

std::string const& VideoExportInterface::error() const {
    return error_text;
}

std::int32_t VideoExportInterface::frame_width() const {
    return width;
}

std::int32_t VideoExportInterface::frame_height() const {
    return height;
}

float VideoExportInterface::frames_per_second() const {
    return frame_rate;
}

std::int32_t VideoExportInterface::frame_rate_scale() const {
    return frame_rate_denominator;
}

std::int32_t VideoExportInterface::frame_rate_rate() const {
    return frame_rate_numerator;
}
}
