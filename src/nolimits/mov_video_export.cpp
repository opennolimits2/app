#include "nolimits/mov_video_export.hpp"
#include "nolimits/video_export_interface.hpp"
#include "nolimits/video_export_encoder.hpp"

#include "engine/allege.hpp"
#include "engine/system.hpp"
#include "engine/lightwave/lightwave_chunk_id.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr auto QUICKTIME_TAG = engine::lightwave::chunk_id("qt  ");
constexpr auto MOVIE_DATA_TAG = engine::lightwave::chunk_id("mdat");
constexpr auto TRACK_TAG = engine::lightwave::chunk_id("trak");
constexpr auto TRACK_HEADER_TAG = engine::lightwave::chunk_id("tkhd");
constexpr auto MEDIA_TAG = engine::lightwave::chunk_id("mdia");
constexpr auto MEDIA_HEADER_TAG = engine::lightwave::chunk_id("mdhd");
constexpr auto HANDLER_TAG = engine::lightwave::chunk_id("hdlr");
constexpr auto MEDIA_HANDLER_TYPE_TAG = engine::lightwave::chunk_id("mhlr");
constexpr auto DATA_HANDLER_TYPE_TAG = engine::lightwave::chunk_id("dhlr");
constexpr auto ALIAS_TAG = engine::lightwave::chunk_id("alis");
constexpr auto MEDIA_INFORMATION_TAG = engine::lightwave::chunk_id("minf");
constexpr auto DATA_INFORMATION_TAG = engine::lightwave::chunk_id("dinf");
constexpr auto DATA_REFERENCE_TAG = engine::lightwave::chunk_id("dref");
constexpr auto SAMPLE_TABLE_TAG = engine::lightwave::chunk_id("stbl");
constexpr auto SAMPLE_DESCRIPTION_TAG = engine::lightwave::chunk_id("stsd");
constexpr auto TIME_TO_SAMPLE_TAG = engine::lightwave::chunk_id("stts");
constexpr auto SAMPLE_TO_CHUNK_TAG = engine::lightwave::chunk_id("stsc");
constexpr auto SAMPLE_SIZE_TAG = engine::lightwave::chunk_id("stsz");
constexpr auto CHUNK_OFFSET_TAG = engine::lightwave::chunk_id("co64");
constexpr std::array<std::uint32_t, 9> MOVIE_TIME_SCALES = {600, 600, 1000000, 600, 1200, 600, 600, 1000000, 1000000};
constexpr std::array<std::uint32_t, 9> MOVIE_FRAME_DURATIONS = {25, 24, 33367, 20, 25, 12, 10, 41708, 16683};
constexpr std::uint32_t QTFF_VERSION = 0x20040600;
constexpr std::uint32_t IDENTITY_SCALE = 0x10000;
constexpr std::uint32_t identity_divider = 0x40000000;
constexpr std::uint32_t track_flags = 0xf;
constexpr std::uint32_t AUDIO_TIME_SCALE = 0xac44;
constexpr float INITIAL_PIXEL_ASPECT = 1.0f;
constexpr std::size_t FRAME_RATE_CHOICE_COUNT = 9;

std::uint32_t video_codec_tag(FrameFormat frame_format) {
    if (frame_format == FrameFormat::rgb24) {
        return engine::lightwave::chunk_id("raw ");
    }
    if (frame_format == FrameFormat::png) {
        return engine::lightwave::chunk_id("png ");
    }
    ASSERT(frame_format == FrameFormat::yuv422);
    return engine::lightwave::chunk_id("2vuy");
}

}

void MovVideoExport::write_identity_matrix(engine::File* out) {
    out->write_uint32_big_endian(IDENTITY_SCALE);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(IDENTITY_SCALE);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(identity_divider);
}

void MovVideoExport::merge_contiguous_chunks(std::vector<MovChunk>& chunks) {
    auto const count = static_cast<std::uint32_t>(chunks.size());
    if (chunks.empty() || (count & 0xfffffffeu) == 0) {
        return;
    }
    std::uint32_t index = 1;
    auto merged = false;
    auto remaining = static_cast<std::uint32_t>(chunks.size());
    while (true) {
        auto& current = chunks[index];
        auto& previous = chunks[index - 1];
        if (current.position == previous.position + previous.size) {
            previous.size = current.size + previous.size;
            previous.sample_count = previous.sample_count + current.sample_count;
            chunks.erase(chunks.begin() + static_cast<std::ptrdiff_t>(index));
            merged = true;
            remaining = static_cast<std::uint32_t>(chunks.size());
            if (index < remaining) {
                continue;
            }
            break;
        }
        index += 1;
        remaining = static_cast<std::uint32_t>(chunks.size());
        if (index >= remaining) {
            break;
        }
    }
    if (merged && remaining != 0) {
        for (std::uint32_t position = 0; position != remaining; ++position) {
            chunks[position].sequence = position + 1;
        }
    }
}

void MovVideoExport::write_string_with_length(engine::File* out, char const* text, std::size_t length) {
    out->write_byte(static_cast<std::uint8_t>(length));
    out->write(text, 1, length);
}

void MovVideoExport::collect_chunk_runs(std::vector<MovChunk> const& chunks, std::vector<MovChunk>& runs) {
    runs.clear();
    if (chunks.empty()) {
        return;
    }
    runs.push_back(chunks[0]);
    if (chunks.size() < 2) {
        return;
    }
    auto previous_count = chunks[0].sample_count;
    for (std::size_t index = 1; index != chunks.size(); ++index) {
        auto const current_count = chunks[index].sample_count;
        if (current_count == previous_count) {
            continue;
        }
        runs.push_back(chunks[index]);
        previous_count = current_count;
    }
}

MovVideoExport::MovVideoExport(FrameFormat frame_format_type, float quality) : VideoExportInterface(frame_format_type, quality) {
    movie_data_position = 0;
    wide_atom_position = 0;
    frame_count = 0;
    pixel_aspect = INITIAL_PIXEL_ASPECT;
}

MovVideoExport::~MovVideoExport() {
    if (file != nullptr) {
        finish();
    }
}

bool MovVideoExport::swapped_channels_for(bool channels) const {
    return frame_format != FrameFormat::yuv422 && channels;
}

bool MovVideoExport::adjust_size(std::int32_t* frame_width, std::int32_t* frame_height, VideoInterlaceMode) const {
    auto result = *frame_width < 0;
    if (*frame_width < 0) {
        *frame_width = 0;
    }
    if (*frame_height < 0) {
        *frame_height = 0;
        result = true;
    }
    auto width_value = *frame_width;
    if (frame_format == FrameFormat::yuv422) {
        width_value = width_value / 2 * 2;
        *frame_width = width_value;
    }
    if (width_value <= 0) {
        *frame_width = 0;
        result = true;
    }
    if (*frame_height <= 0) {
        *frame_height = 0;
        result = true;
    }
    return result;
}

char const* MovVideoExport::extension() const {
    return ".mov";
}

std::int32_t MovVideoExport::recorded_frame_count() const {
    return frame_count;
}

bool MovVideoExport::begin(engine::FilePath const* file_path, std::int32_t frame_width, std::int32_t frame_height, std::int32_t frame_rate_choice,
                             VideoInterlaceMode interlaced, float aspect, bool swapped) {
    std::int32_t size[2] = {frame_height, frame_width};
    finish();
    error_text.assign("Unknown error");
    frame_time_index = 0;
    frame_time_count = 0;
    frame_time_factor = 0.0;
    if (adjust_size(&size[1], &size[0], interlaced)) {
        error_text.assign("Invalid Size");
        return false;
    }
    if (!open_file(file_path, static_cast<std::int32_t>(0x90u), size[1], size[0], frame_rate_choice, interlaced, swapped)) {
        return false;
    }
    frame_count = 0;
    pixel_aspect = aspect;
    auto* const out = file.get();
    out->write_uint32_big_endian(0x20);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("ftyp"));
    out->write_uint32_big_endian(QUICKTIME_TAG);
    out->write_uint32_big_endian(QTFF_VERSION);
    out->write_uint32_big_endian(QUICKTIME_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    wide_atom_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32_big_endian(8);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("wide"));
    movie_data_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(MOVIE_DATA_TAG);
    return true;
}

void MovVideoExport::write_frame_data(engine::File* output, std::vector<std::uint8_t> const* data) {
    auto const position = static_cast<std::uint64_t>(output->tell());
    auto const size = static_cast<std::uint64_t>(data->size());
    if (size != 0) {
        output->write(data->data(), size, 1);
        ASSERT(size < 0xffffffffu);
    }
    video_frame_sizes.push_back(static_cast<std::uint32_t>(size));
    frame_count += 1;
    auto const chunk_count = static_cast<std::uint64_t>(video_chunks.size());
    ASSERT(chunk_count < 0xfffffffeu);
    video_chunks.push_back({.position = position, .size = size & 0xffffffffu, .sequence = static_cast<std::uint32_t>(chunk_count) + 1, .sample_count = 1});
}

void MovVideoExport::write_audio() {
    if (buffered_audio_samples == 0) {
        return;
    }
    auto* const out = file.get();
    auto const position = static_cast<std::uint64_t>(out->tell());
    auto const size = static_cast<std::uint64_t>(buffered_audio_samples) * 4;
    out->write(audio_samples.data(), size, 1);
    auto const chunk_count = static_cast<std::uint64_t>(audio_chunks.size());
    ASSERT(chunk_count < 0xfffffffeu);
    audio_chunks.push_back({.position = position,
                            .size = size,
                            .sequence = static_cast<std::uint32_t>(chunk_count) + 1,
                            .sample_count = static_cast<std::uint32_t>(buffered_audio_samples)});
    auto const flushed = flushed_audio_samples + buffered_audio_samples;
    buffered_audio_samples = 0;
    flushed_audio_samples = flushed;
}

void MovVideoExport::finish() {
    while (encode_queue.size() != 0) {
        drain_queue(true, 0x7fffffff);
    }
    idle_jobs.clear();
    if (file == nullptr) {
        aborted = false;
        movie_data_position = 0;
        wide_atom_position = 0;
        frame_count = 0;
        pixel_aspect = INITIAL_PIXEL_ASPECT;
        return;
    }
    if (buffered_audio_samples != 0) {
        write_audio();
    }
    std::vector<MovChunk> runs;
    merge_contiguous_chunks(video_chunks);
    merge_contiguous_chunks(audio_chunks);
    auto* const out = file.get();
    auto const data_end = out->tell();
    auto const data_size = data_end - static_cast<std::int64_t>(movie_data_position);
    if (data_size >= static_cast<std::int64_t>(0x100000000)) {
        out->seek(static_cast<std::int64_t>(wide_atom_position), engine::SeekOrigin::begin);
        out->write_uint32_big_endian(1);
        out->write_uint32_big_endian(MOVIE_DATA_TAG);
        out->write_uint64_big_endian(static_cast<std::uint64_t>(data_size) + 8);
    } else {
        out->seek(static_cast<std::int64_t>(movie_data_position), engine::SeekOrigin::begin);
        out->write_uint32_big_endian(static_cast<std::uint32_t>(data_size));
    }
    out->seek(data_end, engine::SeekOrigin::begin);
    auto const movie_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("moov"));
    auto const created = static_cast<std::uint32_t>(std::time(nullptr));
    auto const choice = static_cast<std::uint32_t>(frame_rate_index - 1);
    std::uint32_t time_scale = 0x258u;
    std::uint32_t frame_duration = 0x28u;
    if (choice < FRAME_RATE_CHOICE_COUNT) {
        time_scale = MOVIE_TIME_SCALES[choice];
        frame_duration = MOVIE_FRAME_DURATIONS[choice];
    }
    auto const video_frames = static_cast<std::uint32_t>(frame_count);
    auto const audio_seconds = static_cast<double>(static_cast<std::int64_t>(flushed_audio_samples)) / 44100.0;
    auto const audio_scaled = audio_seconds * static_cast<double>(time_scale);
    auto const audio_adjustment = !(audio_scaled >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5;
    auto const timestamp = created + 0x7c25b080u;
    out->write_uint32_big_endian(0x6c);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("mvhd"));
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(timestamp);
    out->write_uint32_big_endian(timestamp);
    out->write_uint32_big_endian(time_scale);
    auto const video_duration = video_frames * frame_duration;
    auto const audio_duration = static_cast<std::int32_t>(audio_scaled + audio_adjustment);
    out->write_uint32_big_endian(video_duration > static_cast<std::uint32_t>(audio_duration) ? video_duration : static_cast<std::uint32_t>(audio_duration));
    out->write_uint32_big_endian(IDENTITY_SCALE);
    out->write_uint16_big_endian(0x100);
    for (std::int32_t index = 0; index != 10; ++index) {
        out->write_byte(0);
    }
    write_identity_matrix(out);
    for (std::int32_t index = 0; index != 6; ++index) {
        out->write_uint32_big_endian(0);
    }
    out->write_uint32_big_endian(2);
    auto video_track_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(TRACK_TAG);
    out->write_uint32_big_endian(0x5c);
    out->write_uint32_big_endian(TRACK_HEADER_TAG);
    out->write_uint32_big_endian(track_flags);
    out->write_uint32_big_endian(timestamp);
    out->write_uint32_big_endian(timestamp);
    out->write_uint32_big_endian(1);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(video_duration);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(0);
    write_identity_matrix(out);
    auto const frame_width_value = frame_width();
    out->write_uint32_big_endian(static_cast<std::uint32_t>(frame_width_value) << 16);
    auto const frame_height_value = frame_height();
    out->write_uint32_big_endian(static_cast<std::uint32_t>(frame_height_value) << 16);
    auto const scaled_width = pixel_aspect * static_cast<float>(frame_width());
    auto const aperture_adjustment = !(scaled_width >= 0.0f) ? -0.49999988f : 0.5f;
    out->write_uint32_big_endian(0x44);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("tapt"));
    out->write_uint32_big_endian(0x14);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("clef"));
    out->write_uint32_big_endian(0);
    auto const aperture_width = static_cast<std::int32_t>(scaled_width + aperture_adjustment);
    out->write_uint16_big_endian(static_cast<std::uint16_t>(aperture_width));
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(static_cast<std::uint16_t>(frame_height()));
    out->write_uint16_big_endian(0);
    out->write_uint32_big_endian(0x14);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("prof"));
    out->write_uint32_big_endian(0);
    out->write_uint16_big_endian(static_cast<std::uint16_t>(aperture_width));
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(static_cast<std::uint16_t>(frame_height()));
    out->write_uint16_big_endian(0);
    out->write_uint32_big_endian(0x14);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("enof"));
    out->write_uint32_big_endian(0);
    out->write_uint16_big_endian(static_cast<std::uint16_t>(frame_width()));
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(static_cast<std::uint16_t>(frame_height()));
    out->write_uint16_big_endian(0);
    auto const video_media_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(MEDIA_TAG);
    out->write_uint32_big_endian(0x20);
    out->write_uint32_big_endian(MEDIA_HEADER_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(timestamp);
    out->write_uint32_big_endian(timestamp);
    out->write_uint32_big_endian(time_scale);
    out->write_uint32_big_endian(video_duration);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(0);
    auto const* const media_handler = "NL3D MOV Export";
    auto const media_handler_length = std::strlen(media_handler);
    ASSERT(media_handler_length < 0x100);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(media_handler_length) + 0x21);
    out->write_uint32_big_endian(HANDLER_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(MEDIA_HANDLER_TYPE_TAG);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("vide"));
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    write_string_with_length(out, media_handler, media_handler_length);
    auto const video_information_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(MEDIA_INFORMATION_TAG);
    out->write_uint32_big_endian(0x14);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("vmhd"));
    out->write_uint32_big_endian(1);
    out->write_uint16_big_endian(0x40);
    out->write_uint16_big_endian(0x8000);
    out->write_uint16_big_endian(0x8000);
    out->write_uint16_big_endian(0x8000);
    auto const* const data_handler = "Data Handler";
    auto const data_handler_length = std::strlen(data_handler);
    ASSERT(data_handler_length < 0x100);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(data_handler_length) + 0x21);
    out->write_uint32_big_endian(HANDLER_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(DATA_HANDLER_TYPE_TAG);
    out->write_uint32_big_endian(ALIAS_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    write_string_with_length(out, data_handler, data_handler_length);
    out->write_uint32_big_endian(0x24);
    out->write_uint32_big_endian(DATA_INFORMATION_TAG);
    out->write_uint32_big_endian(0x1c);
    out->write_uint32_big_endian(DATA_REFERENCE_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(1);
    out->write_uint32_big_endian(0xc);
    out->write_uint32_big_endian(ALIAS_TAG);
    out->write_uint32_big_endian(1);
    auto const video_table_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(SAMPLE_TABLE_TAG);
    auto const video_description_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(SAMPLE_DESCRIPTION_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(1);
    auto const video_entry_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(video_codec_tag(frame_format));
    out->write_uint32_big_endian(0);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(1);
    out->write_uint16_big_endian(1);
    out->write_uint16_big_endian(frame_format == FrameFormat::png ? 1 : 0);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("appl"));
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint16_big_endian(static_cast<std::uint16_t>(frame_width()));
    out->write_uint16_big_endian(static_cast<std::uint16_t>(frame_height()));
    out->write_uint16_big_endian(0x48);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(0x48);
    out->write_uint16_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint16_big_endian(1);
    auto const* const compressor_name = "None";
    auto const compressor_name_length = std::strlen(compressor_name);
    ASSERT(compressor_name_length <= 0x1f);
    write_string_with_length(out, compressor_name, compressor_name_length);
    for (auto padding = 0x1f - compressor_name_length; compressor_name_length <= 0x1e && padding != 0; --padding) {
        out->write_byte(0);
    }
    out->write_uint16_big_endian(0x18);
    out->write_uint16_big_endian(0xffff);
    auto const pixel_aspect_scaled = pixel_aspect * 10000.0f;
    auto const pixel_aspect_adjustment = !(pixel_aspect_scaled >= 0.0f) ? -0.49999988f : 0.5f;
    out->write_uint32_big_endian(0x10);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("pasp"));
    out->write_uint32_big_endian(static_cast<std::uint32_t>(static_cast<std::int32_t>(pixel_aspect_scaled + pixel_aspect_adjustment)));
    out->write_uint32_big_endian(0x2710);
    out->write_uint32_big_endian(0xa);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("fiel"));
    if (interlace_mode == VideoInterlaceMode::lower_field_first) {
        out->write_byte(2);
        out->write_byte(6);
    } else if (interlace_mode == VideoInterlaceMode::upper_field_first) {
        out->write_byte(2);
        out->write_byte(1);
    } else {
        out->write_byte(1);
        out->write_byte(0);
    }
    auto const video_entry_end = out->tell();
    out->seek(video_entry_position, engine::SeekOrigin::begin);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(video_entry_end - video_entry_position));
    out->seek(video_entry_end, engine::SeekOrigin::begin);
    auto const video_description_end = out->tell();
    out->seek(video_description_position, engine::SeekOrigin::begin);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(video_description_end - video_description_position));
    out->seek(video_description_end, engine::SeekOrigin::begin);
    out->write_uint32_big_endian(0x18);
    out->write_uint32_big_endian(TIME_TO_SAMPLE_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(1);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(frame_count));
    out->write_uint32_big_endian(frame_duration);
    collect_chunk_runs(video_chunks, runs);
    auto const video_run_count = static_cast<std::uint64_t>(runs.size());
    ASSERT(video_run_count < 0x15555554u);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(video_run_count) * 12 + 0x10);
    out->write_uint32_big_endian(SAMPLE_TO_CHUNK_TAG);
    out->write_uint32_big_endian(0);
    ASSERT(video_run_count <= UINT32_MAX);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(video_run_count));
    for (auto const& run : runs) {
        out->write_uint32_big_endian(run.sequence);
        out->write_uint32_big_endian(run.sample_count);
        out->write_uint32_big_endian(1);
    }
    auto const video_frame_count = static_cast<std::uint64_t>(video_frame_sizes.size());
    ASSERT(video_frame_count * 4 + 0x14 <= UINT32_MAX);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(video_frame_count) * 4 + 0x14);
    out->write_uint32_big_endian(SAMPLE_SIZE_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    ASSERT(video_frame_count <= UINT32_MAX);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(video_frame_count));
    for (auto const frame_size : video_frame_sizes) {
        out->write_uint32_big_endian(frame_size);
    }
    auto const video_chunk_total = static_cast<std::uint64_t>(video_chunks.size());
    ASSERT(video_chunk_total < 0x1ffffffeu);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(video_chunk_total * sizeof(std::uint64_t)) + 0x10);
    out->write_uint32_big_endian(CHUNK_OFFSET_TAG);
    out->write_uint32_big_endian(0);
    ASSERT(video_chunk_total <= UINT32_MAX);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(video_chunk_total));
    for (auto const& chunk : video_chunks) {
        out->write_uint64_big_endian(chunk.position);
    }
    auto patch_atom_size = [&](std::int64_t atom_position) {
        auto const atom_end = out->tell();
        auto const atom_size = atom_end - atom_position;
        ASSERT(atom_size <= static_cast<std::int64_t>(0xfffffffe));
        out->seek(atom_position, engine::SeekOrigin::begin);
        out->write_uint32_big_endian(static_cast<std::uint32_t>(atom_size));
        out->seek(atom_end, engine::SeekOrigin::begin);
    };
    patch_atom_size(video_table_position);
    patch_atom_size(video_information_position);
    patch_atom_size(video_media_position);
    {
        auto const track_end = out->tell();
        out->seek(video_track_position, engine::SeekOrigin::begin);
        out->write_uint32_big_endian(static_cast<std::uint32_t>(track_end) - static_cast<std::uint32_t>(video_track_position));
        out->seek(track_end, engine::SeekOrigin::begin);
    }
    auto const audio_track_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(TRACK_TAG);
    out->write_uint32_big_endian(0x5c);
    out->write_uint32_big_endian(TRACK_HEADER_TAG);
    out->write_uint32_big_endian(track_flags);
    out->write_uint32_big_endian(timestamp);
    out->write_uint32_big_endian(timestamp);
    out->write_uint32_big_endian(2);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(audio_duration));
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(0x100);
    out->write_uint16_big_endian(0);
    write_identity_matrix(out);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    auto const audio_media_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(MEDIA_TAG);
    out->write_uint32_big_endian(0x20);
    out->write_uint32_big_endian(MEDIA_HEADER_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(timestamp);
    out->write_uint32_big_endian(timestamp);
    out->write_uint32_big_endian(AUDIO_TIME_SCALE);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(flushed_audio_samples));
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(0);
    auto const* const audio_media_handler = "NL3D MOV Export";
    auto const audio_media_handler_length = std::strlen(audio_media_handler);
    ASSERT(audio_media_handler_length <= 0xff);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(audio_media_handler_length) + 0x21);
    out->write_uint32_big_endian(HANDLER_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(MEDIA_HANDLER_TYPE_TAG);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("soun"));
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    write_string_with_length(out, audio_media_handler, audio_media_handler_length);
    auto const audio_information_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(MEDIA_INFORMATION_TAG);
    out->write_uint32_big_endian(0x10);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("smhd"));
    out->write_uint32_big_endian(0);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(0);
    auto const* const audio_data_handler = "Data Handler";
    auto const audio_data_handler_length = std::strlen(audio_data_handler);
    ASSERT(audio_data_handler_length <= 0xff);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(audio_data_handler_length) + 0x21);
    out->write_uint32_big_endian(HANDLER_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(DATA_HANDLER_TYPE_TAG);
    out->write_uint32_big_endian(ALIAS_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(0);
    write_string_with_length(out, audio_data_handler, audio_data_handler_length);
    out->write_uint32_big_endian(0x24);
    out->write_uint32_big_endian(DATA_INFORMATION_TAG);
    out->write_uint32_big_endian(0x1c);
    out->write_uint32_big_endian(DATA_REFERENCE_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(1);
    out->write_uint32_big_endian(0xc);
    out->write_uint32_big_endian(ALIAS_TAG);
    out->write_uint32_big_endian(1);
    auto const audio_table_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(SAMPLE_TABLE_TAG);
    auto const audio_description_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(SAMPLE_DESCRIPTION_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(1);
    auto const audio_entry_position = out->tell();
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(engine::lightwave::chunk_id("sowt"));
    out->write_uint32_big_endian(0);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(1);
    out->write_uint16_big_endian(1);
    out->write_uint16_big_endian(0);
    out->write_uint32_big_endian(0);
    out->write_uint16_big_endian(2);
    out->write_uint16_big_endian(0x10);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(0);
    out->write_uint16_big_endian(static_cast<std::uint16_t>(AUDIO_TIME_SCALE));
    out->write_uint16_big_endian(0);
    out->write_uint32_big_endian(1);
    out->write_uint32_big_endian(2);
    out->write_uint32_big_endian(4);
    out->write_uint32_big_endian(2);
    auto const audio_entry_end = out->tell();
    out->seek(audio_entry_position, engine::SeekOrigin::begin);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(audio_entry_end) - static_cast<std::uint32_t>(audio_entry_position));
    out->seek(audio_entry_end, engine::SeekOrigin::begin);
    auto const audio_description_end = out->tell();
    out->seek(audio_description_position, engine::SeekOrigin::begin);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(audio_description_end) - static_cast<std::uint32_t>(audio_description_position));
    out->seek(audio_description_end, engine::SeekOrigin::begin);
    out->write_uint32_big_endian(0x18);
    out->write_uint32_big_endian(TIME_TO_SAMPLE_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(1);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(flushed_audio_samples));
    out->write_uint32_big_endian(1);
    collect_chunk_runs(audio_chunks, runs);
    auto const audio_run_count = static_cast<std::uint64_t>(runs.size());
    ASSERT(audio_run_count < 0x15555554u);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(audio_run_count) * 12 + 0x10);
    out->write_uint32_big_endian(SAMPLE_TO_CHUNK_TAG);
    out->write_uint32_big_endian(0);
    ASSERT(audio_run_count <= UINT32_MAX);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(audio_run_count));
    for (auto const& run : runs) {
        out->write_uint32_big_endian(run.sequence);
        out->write_uint32_big_endian(run.sample_count);
        out->write_uint32_big_endian(1);
    }
    out->write_uint32_big_endian(0x14);
    out->write_uint32_big_endian(SAMPLE_SIZE_TAG);
    out->write_uint32_big_endian(0);
    out->write_uint32_big_endian(1);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(flushed_audio_samples));
    auto const audio_chunk_total = static_cast<std::uint64_t>(audio_chunks.size());
    ASSERT(audio_chunk_total <= 0x1ffffffdu);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(audio_chunk_total * sizeof(std::uint64_t)) + 0x10);
    out->write_uint32_big_endian(CHUNK_OFFSET_TAG);
    out->write_uint32_big_endian(0);
    ASSERT(audio_chunk_total <= UINT32_MAX);
    out->write_uint32_big_endian(static_cast<std::uint32_t>(audio_chunk_total));
    for (auto const& chunk : audio_chunks) {
        out->write_uint64_big_endian(chunk.position);
    }
    patch_atom_size(audio_table_position);
    patch_atom_size(audio_information_position);
    patch_atom_size(audio_media_position);
    {
        auto const track_end = out->tell();
        auto const track_size = track_end - audio_track_position;
        ASSERT(track_size < static_cast<std::int64_t>(0xffffffff));
        out->seek(audio_track_position, engine::SeekOrigin::begin);
        out->write_uint32_big_endian(static_cast<std::uint32_t>(track_size));
        out->seek(track_end, engine::SeekOrigin::begin);
    }
    {
        auto const movie_end = out->tell();
        out->seek(movie_position, engine::SeekOrigin::begin);
        out->write_uint32_big_endian(static_cast<std::uint32_t>(movie_end) - static_cast<std::uint32_t>(movie_position));
        out->seek(movie_end, engine::SeekOrigin::begin);
    }
    file->close();
    if (file != nullptr) {
        auto released = std::move(file);
        width = 0;
        height = 0;
        buffered_audio_samples = 0;
        flushed_audio_samples = 0;
    }
    frame_rate_index = 0;
    frame_rate = 15.0f;
    aborted = false;
    second_field_pending = false;
    frame_requested = false;
    aborted = false;
    movie_data_position = 0;
    wide_atom_position = 0;
    frame_count = 0;
    pixel_aspect = INITIAL_PIXEL_ASPECT;
}

}
