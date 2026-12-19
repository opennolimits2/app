#include "nolimits/avi_video_export.hpp"
#include "nolimits/video_export_interface.hpp"
#include "nolimits/video_export_encoder.hpp"

#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/system.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

consteval std::uint32_t four_character_code(char const (&text)[5]) {
    return static_cast<std::uint32_t>(static_cast<std::uint8_t>(text[0])) | (static_cast<std::uint32_t>(static_cast<std::uint8_t>(text[1])) << 8) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(text[2])) << 16) | (static_cast<std::uint32_t>(static_cast<std::uint8_t>(text[3])) << 24);
}

constexpr auto RIFF_TAG = four_character_code("RIFF");
constexpr auto LIST_TAG = four_character_code("LIST");
constexpr auto STREAM_LIST_TAG = four_character_code("strl");
constexpr auto STREAM_HEADER_TAG = four_character_code("strh");
constexpr auto STREAM_FORMAT_TAG = four_character_code("strf");
constexpr auto MOTION_JPEG_TAG = four_character_code("MJPG");
constexpr auto SUPER_INDEX_TAG = four_character_code("indx");
constexpr auto MOVIE_LIST_TAG = four_character_code("movi");
constexpr auto UNCOMPRESSED_VIDEO_CHUNK_TAG = four_character_code("00db");
constexpr auto COMPRESSED_VIDEO_CHUNK_TAG = four_character_code("00dc");
constexpr auto AUDIO_CHUNK_TAG = four_character_code("01wb");
constexpr std::uint32_t main_header_flags = 0x110;
constexpr std::uint32_t VIDEO_STREAM_HEADER_SIZE = 0x38;
constexpr std::uint32_t BITMAP_HEADER_SIZE = 0x28;
constexpr std::uint32_t SUPER_INDEX_SIZE = 0x4018;
constexpr std::uint32_t STANDARD_INDEX_LONGS = 2;
constexpr std::uint32_t SUPER_INDEX_LONGS = 4;
constexpr std::uint32_t SUPER_INDEX_ENTRY_COUNT = 0x400;
constexpr std::uint32_t OPENDML_HEADER_SIZE = 0xf8;
constexpr std::uint32_t DEFAULT_VIDEO_QUALITY = 0x2710;
constexpr std::uint32_t AUDIO_BUFFER_SIZE = 0x2b110;
constexpr std::uint32_t AUDIO_SAMPLE_SIZE = 4;
constexpr std::uint32_t AUDIO_FORMAT_SIZE = 0x12;
constexpr std::uint16_t WAVE_FORMAT_PCM = 1;
constexpr std::uint16_t AUDIO_CHANNEL_COUNT = 2;
constexpr std::uint32_t AVIIF_KEYFRAME = 0x10;
constexpr std::int64_t PROJECTED_HEADER_SIZE = 0x2b118;
constexpr std::int64_t RIFF_SIZE_LIMIT = 0x3fffffff;
constexpr std::array<std::uint32_t, 9> MICROSECONDS_PER_FRAME = {41666, 40000, 33367, 33333, 20833, 20000, 16666, 41708, 16683};
constexpr std::size_t FRAME_RATE_CHOICE_COUNT = 9;

}

void AviVideoExport::write_stream_index_entries(engine::File* out, AviStreamIndex const& entry) {
    for (auto const& index_entry : entry.entries) {
        out->write_uint32(index_entry.offset);
        out->write_uint32(index_entry.size);
    }
}

AviVideoExport::AviVideoExport(FrameFormat frame_format_type, float quality) : VideoExportInterface(frame_format_type, quality) {
    compressed_frames = frame_format_type == FrameFormat::jpeg;
    reset();
}

AviVideoExport::~AviVideoExport() {
    if (file != nullptr) {
        finish();
    }
}

void AviVideoExport::reset() {
    if (file != nullptr) {
        file->close();
        if (file != nullptr) {
            auto released = std::move(file);
        }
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
    error_text.assign("Unknown error");
    frame_time_index = 0;
    frame_time_count = 0;
    frame_time_factor = 0.0;
    riff_position = 0;
    riff_index = 0;
    first_riff_frame_count = 0;
    header_frame_count_position = 0;
    frame_count = 0;
    flushed_audio_samples = 0;
    opendml_frame_count_position = 0;
    video_index_count_position = 0;
    video_index_entries_position = 0;
    audio_index_count_position = 0;
    audio_index_entries_position = 0;
    riff_size_position = 0;
    video_length_position = 0;
    movie_size_position = 0;
    audio_length_position = 0;
    video_indexes.clear();
    audio_indexes.clear();
    chunk_index.clear();
}

bool AviVideoExport::adjust_size(std::int32_t* frame_width, std::int32_t* frame_height, VideoInterlaceMode interlaced) const {
    auto result = *frame_width < 1;
    if (*frame_width <= 0) {
        *frame_width = 0;
    }
    auto height_value = *frame_height;
    if (height_value <= 0) {
        height_value = 0;
        *frame_height = 0;
        result = true;
    }
    if (compressed_frames) {
        auto width_value = *frame_width;
        width_value = width_value < 0 ? width_value + 7 : width_value;
        width_value &= static_cast<std::int32_t>(0xfffffff8u);
        *frame_width = width_value;
        auto const divisor = interlaced == VideoInterlaceMode::progressive ? 8 : 16;
        auto const shift = interlaced != VideoInterlaceMode::progressive ? 4 : 3;
        height_value = (*frame_height / divisor) << shift;
        *frame_height = height_value;
    }
    if (*frame_width <= 0) {
        *frame_width = 0;
        result = true;
        if (*frame_height <= 0) {
            *frame_height = 0;
        }
        return result;
    }
    if (height_value <= 0) {
        *frame_height = 0;
        result = true;
    }
    return result;
}

char const* AviVideoExport::extension() const {
    return ".avi";
}

std::int32_t AviVideoExport::recorded_frame_count() const {
    return frame_count;
}

bool AviVideoExport::begin(engine::FilePath const* file_path, std::int32_t frame_width, std::int32_t frame_height, std::int32_t frame_rate_choice,
                             VideoInterlaceMode interlaced, float, bool swapped) {
    std::int32_t size[2] = {frame_height, frame_width};
    if (is_open()) {
        finish();
    }
    reset();
    if (adjust_size(&size[1], &size[0], interlaced)) {
        error_text.assign("Invalid size");
        return false;
    }
    auto const adjusted_height = size[0];
    auto const adjusted_width = size[1];
    auto const padded_row_bytes = adjusted_width * 3 + (adjusted_width & 3);
    auto const reserved_space = padded_row_bytes * adjusted_height + static_cast<std::int32_t>(0xb00000u);
    if (!open_file(file_path, reserved_space, adjusted_width, adjusted_height, frame_rate_choice, interlaced, swapped)) {
        return false;
    }
    auto const frame_bytes = static_cast<std::uint32_t>(adjusted_width * 3 + (adjusted_width & 3)) * static_cast<std::uint32_t>(adjusted_height);
    riff_position = 0;
    riff_index = 0;
    auto* const out = file.get();
    out->write_uint32(RIFF_TAG);
    riff_size_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32(0);
    out->write_uint32(four_character_code("AVI "));
    out->write_uint32(LIST_TAG);
    auto const header_list_position = out->tell();
    out->write_uint32(0);
    out->write_uint32(four_character_code("hdrl"));
    out->write_uint32(four_character_code("avih"));
    auto const main_header_position = out->tell();
    out->write_uint32(0);
    auto const scale = frame_rate_scale();
    auto const rate = frame_rate_rate();
    auto const choice = static_cast<std::uint32_t>(frame_rate_choice - 1);
    out->write_uint32(choice <= FRAME_RATE_CHOICE_COUNT - 1 ? MICROSECONDS_PER_FRAME[choice] : 0x1046au);
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(main_header_flags);
    header_frame_count_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(2);
    out->write_uint32(0);
    out->write_uint32(static_cast<std::uint32_t>(adjusted_width));
    out->write_uint32(static_cast<std::uint32_t>(adjusted_height));
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(0);
    auto const main_header_end = out->tell();
    out->seek(main_header_position, engine::SeekOrigin::begin);
    out->write_uint32(static_cast<std::uint32_t>(main_header_end - main_header_position - 4));
    out->seek(main_header_end, engine::SeekOrigin::begin);
    out->write_uint32(LIST_TAG);
    auto const video_list_position = out->tell();
    out->write_uint32(0);
    out->write_uint32(STREAM_LIST_TAG);
    out->write_uint32(STREAM_HEADER_TAG);
    out->write_uint32(VIDEO_STREAM_HEADER_SIZE);
    out->write_uint32(four_character_code("vids"));
    out->write_uint32(!compressed_frames ? four_character_code("DIB ") : MOTION_JPEG_TAG);
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(static_cast<std::uint32_t>(scale));
    out->write_uint32(static_cast<std::uint32_t>(rate));
    out->write_uint32(0);
    video_length_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32(0);
    out->write_uint32(frame_bytes);
    std::uint32_t video_quality = DEFAULT_VIDEO_QUALITY;
    if (compressed_frames) {
        auto const scaled = jpeg_quality * 10000.0f;
        auto const adjustment = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
        auto const rounded = static_cast<std::uint32_t>(static_cast<std::int32_t>(scaled + adjustment));
        video_quality = rounded < video_quality ? rounded : video_quality;
    }
    out->write_uint32(video_quality);
    out->write_uint32(0);
    out->write_uint16(0);
    out->write_uint16(0);
    out->write_uint16(static_cast<std::uint16_t>(adjusted_width));
    out->write_uint16(static_cast<std::uint16_t>(adjusted_height));
    out->write_uint32(STREAM_FORMAT_TAG);
    out->write_uint32(BITMAP_HEADER_SIZE);
    out->write_uint32(BITMAP_HEADER_SIZE);
    out->write_uint32(static_cast<std::uint32_t>(adjusted_width));
    out->write_uint32(static_cast<std::uint32_t>(adjusted_height));
    out->write_uint16(1);
    out->write_uint16(0x18);
    out->write_uint32(!compressed_frames ? 0 : MOTION_JPEG_TAG);
    out->write_uint32(frame_bytes);
    auto const pixels_per_meter = !compressed_frames ? 0xb12u : 0;
    out->write_uint32(pixels_per_meter);
    out->write_uint32(pixels_per_meter);
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(SUPER_INDEX_TAG);
    out->write_uint32(SUPER_INDEX_SIZE);
    out->write_uint16(SUPER_INDEX_LONGS);
    out->write_byte(0);
    out->write_byte(0);
    video_index_count_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32(0);
    out->write_uint32(!compressed_frames ? UNCOMPRESSED_VIDEO_CHUNK_TAG : COMPRESSED_VIDEO_CHUNK_TAG);
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(0);
    video_index_entries_position = static_cast<std::uint64_t>(out->tell());
    for (std::uint32_t index = SUPER_INDEX_ENTRY_COUNT; index != 0; --index) {
        out->write_uint64(0);
        out->write_uint32(0);
        out->write_uint32(0);
    }
    auto video_list_end = out->tell();
    auto video_list_size = video_list_end - video_list_position - 4;
    if ((video_list_size & 1) != 0) {
        out->write_byte(0);
        video_list_size += 1;
        video_list_end += 1;
    }
    out->seek(video_list_position, engine::SeekOrigin::begin);
    out->write_uint32(static_cast<std::uint32_t>(video_list_size));
    out->seek(video_list_end, engine::SeekOrigin::begin);
    out->write_uint32(LIST_TAG);
    auto const audio_list_position = out->tell();
    out->write_uint32(0);
    out->write_uint32(STREAM_LIST_TAG);
    out->write_uint32(STREAM_HEADER_TAG);
    out->write_uint32(VIDEO_STREAM_HEADER_SIZE);
    out->write_uint32(four_character_code("auds"));
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(2u);
    out->write_uint32(0x15888u);
    out->write_uint32(0);
    audio_length_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32(0);
    out->write_uint32(AUDIO_BUFFER_SIZE);
    out->write_uint32(DEFAULT_VIDEO_QUALITY);
    out->write_uint32(AUDIO_SAMPLE_SIZE);
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(STREAM_FORMAT_TAG);
    out->write_uint32(AUDIO_FORMAT_SIZE);
    out->write_uint16(WAVE_FORMAT_PCM);
    out->write_uint16(AUDIO_CHANNEL_COUNT);
    out->write_uint32(0xac44u);
    out->write_uint32(AUDIO_BUFFER_SIZE);
    out->write_uint16(4);
    out->write_uint16(0x10);
    out->write_uint16(0);
    out->write_uint32(SUPER_INDEX_TAG);
    out->write_uint32(SUPER_INDEX_SIZE);
    out->write_uint16(SUPER_INDEX_LONGS);
    out->write_byte(0);
    out->write_byte(0);
    audio_index_count_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32(0);
    out->write_uint32(AUDIO_CHUNK_TAG);
    out->write_uint32(0);
    out->write_uint32(0);
    out->write_uint32(0);
    audio_index_entries_position = static_cast<std::uint64_t>(out->tell());
    for (std::uint32_t index = SUPER_INDEX_ENTRY_COUNT; index != 0; --index) {
        out->write_uint64(0);
        out->write_uint32(0);
        out->write_uint32(0);
    }
    auto const audio_list_end = out->tell();
    auto const audio_list_size = static_cast<std::uint32_t>(audio_list_end) - static_cast<std::uint32_t>(audio_list_position) - 4;
    out->seek(audio_list_position, engine::SeekOrigin::begin);
    out->write_uint32(audio_list_size);
    out->seek(audio_list_end, engine::SeekOrigin::begin);
    out->write_uint32(LIST_TAG);
    auto const opendml_list_position = out->tell();
    out->write_uint32(0);
    out->write_uint32(four_character_code("odml"));
    out->write_uint32(four_character_code("dmlh"));
    out->write_uint32(OPENDML_HEADER_SIZE);
    opendml_frame_count_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32(0);
    for (std::uint32_t index = 0xf4u; index != 0; --index) {
        out->write_byte(0);
    }
    auto opendml_list_end = out->tell();
    auto opendml_list_size = opendml_list_end - opendml_list_position - 4;
    if ((opendml_list_size & 1) != 0) {
        out->write_byte(0);
        opendml_list_size += 1;
        opendml_list_end += 1;
    }
    out->seek(opendml_list_position, engine::SeekOrigin::begin);
    out->write_uint32(static_cast<std::uint32_t>(opendml_list_size));
    out->seek(opendml_list_end, engine::SeekOrigin::begin);
    auto const header_list_end = out->tell();
    out->seek(header_list_position, engine::SeekOrigin::begin);
    out->write_uint32(static_cast<std::uint32_t>(header_list_end) - static_cast<std::uint32_t>(header_list_position) - 4);
    out->seek(header_list_end, engine::SeekOrigin::begin);
    out->write_uint32(LIST_TAG);
    movie_size_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32(0);
    out->write_uint32(MOVIE_LIST_TAG);
    AviStreamIndex entry;
    entry.position = static_cast<std::uint64_t>(out->tell()) + 8;
    entry.entry_count = 0;
    video_indexes.push_back(entry);
    audio_indexes.push_back(entry);
    return true;
}

bool AviVideoExport::has_space_for(bool* starts_new_riff, std::int32_t size) {
    *starts_new_riff = false;
    if (file == nullptr) {
        return false;
    }
    auto const record_bytes = static_cast<std::uint64_t>(static_cast<std::uint32_t>(size + 8));
    std::uint64_t projected = 0;
    if (riff_index != 0) {
        projected = record_bytes + static_cast<std::uint64_t>(PROJECTED_HEADER_SIZE);
    } else {
        projected = static_cast<std::uint64_t>(PROJECTED_HEADER_SIZE) + record_bytes +
                    static_cast<std::uint64_t>(chunk_index.size() * sizeof(AviChunkIndexEntry)) + 0x18;
    }
    for (auto const& index : video_indexes) {
        projected += static_cast<std::uint64_t>((index.entries.size() * sizeof(AviIndexEntry)) + 0x20);
    }
    for (auto const& index : audio_indexes) {
        projected += static_cast<std::uint64_t>((index.entries.size() * sizeof(AviIndexEntry)) + 0x20);
    }
    auto const position = static_cast<std::uint64_t>(file->tell());
    auto const projected_end = position + projected;
    projected += static_cast<std::uint64_t>(0xa00000);
    auto const free_space = engine::System::free_disk_space(path);
    *starts_new_riff = static_cast<std::int64_t>(projected_end - riff_position) > RIFF_SIZE_LIMIT;
    return static_cast<std::int64_t>(projected) <= free_space;
}

void AviVideoExport::finish_riff() {
    auto* const out = file.get();
    out->flush();
    auto const movie_end = out->tell();
    auto const movie_size = movie_end - static_cast<std::int64_t>(movie_size_position);
    ASSERT(0 <= movie_size - 4 && movie_size - 4 <= UINT32_MAX);
    out->seek(static_cast<std::int64_t>(movie_size_position), engine::SeekOrigin::begin);
    out->write_uint32(static_cast<std::uint32_t>(movie_size) - 4);
    out->seek(movie_end, engine::SeekOrigin::begin);
    if (riff_index == 0) {
        auto const resume_position = out->tell();
        out->seek(static_cast<std::int64_t>(header_frame_count_position), engine::SeekOrigin::begin);
        out->write_uint32(static_cast<std::uint32_t>(first_riff_frame_count));
        out->seek(resume_position, engine::SeekOrigin::begin);
        auto const index_bytes = static_cast<std::uint64_t>(chunk_index.size() * sizeof(AviChunkIndexEntry));
        if (index_bytes >= 0xfffffff1u) {
            engine::throw_runtime_exception("too many AVI frames");
        }
        out->write_uint32(four_character_code("idx1"));
        out->write_uint32(static_cast<std::uint32_t>(index_bytes) & 0xfffffff0u);
        for (auto const& entry : chunk_index) {
            out->write_uint32(entry.chunk_id);
            out->write_uint32(entry.flags);
            out->write_uint32(entry.offset);
            out->write_uint32(entry.size);
        }
    }
    auto const end = out->tell();
    auto const riff_size = static_cast<std::uint32_t>(end) - static_cast<std::uint32_t>(riff_position) - 8;
    out->seek(static_cast<std::int64_t>(riff_size_position), engine::SeekOrigin::begin);
    out->write_uint32(riff_size);
    out->seek(end, engine::SeekOrigin::begin);
}

void AviVideoExport::begin_riff() {
    auto* const out = file.get();
    riff_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32(RIFF_TAG);
    riff_size_position = riff_position + 4;
    out->write_uint32(0);
    out->write_uint32(four_character_code("AVIX"));
    out->write_uint32(LIST_TAG);
    movie_size_position = static_cast<std::uint64_t>(out->tell());
    out->write_uint32(0);
    out->write_uint32(MOVIE_LIST_TAG);
    AviStreamIndex entry;
    entry.position = static_cast<std::uint64_t>(out->tell()) + 8;
    entry.entry_count = 0;
    video_indexes.push_back(entry);
    audio_indexes.push_back(entry);
    riff_index += 1;
}

void AviVideoExport::write_frame_data(engine::File* output, std::vector<std::uint8_t> const* data) {
    bool starts_new_riff = false;
    auto const size = static_cast<std::uint64_t>(data->size());
    ASSERT(size < 0xffffffffu);
    auto const has_space = has_space_for(&starts_new_riff, static_cast<std::int32_t>(size));
    aborted = !has_space;
    if (!has_space) {
        engine::log_notice("Aborting video export. Harddrive might be full.\n");
        return;
    }
    if (starts_new_riff) {
        finish_riff();
        begin_riff();
    }
    auto const chunk_tag = !compressed_frames ? UNCOMPRESSED_VIDEO_CHUNK_TAG : COMPRESSED_VIDEO_CHUNK_TAG;
    auto const frame_size = static_cast<std::uint32_t>(size);
    if (riff_index == 0) {
        auto const chunk_offset = output->tell() - static_cast<std::int64_t>(movie_size_position) - 4;
        ASSERT(0 <= chunk_offset && chunk_offset <= UINT32_MAX);
        chunk_index.push_back({.chunk_id = chunk_tag, .flags = AVIIF_KEYFRAME, .offset = static_cast<std::uint32_t>(chunk_offset), .size = frame_size});
    }
    output->write_uint32(chunk_tag);
    output->write_uint32(frame_size);
    ASSERT(!video_indexes.empty());
    auto& entry = video_indexes.back();
    entry.entries.push_back({.offset = 0, .size = 0});
    auto const frame_offset = output->tell() - static_cast<std::int64_t>(entry.position);
    ASSERT(static_cast<std::uint64_t>(frame_offset) < 0xffffffffu);
    entry.entries.back() = {.offset = static_cast<std::uint32_t>(frame_offset), .size = frame_size};
    entry.entry_count += 1;
    output->write(data->data(), 1, frame_size);
    if (riff_index == 0) {
        first_riff_frame_count += 1;
    }
    frame_count += 1;
}

void AviVideoExport::write_audio() {
    auto const audio_bytes = static_cast<std::uint32_t>(buffered_audio_samples) * 4;
    auto* const out = file.get();
    if (riff_index == 0) {
        auto const chunk_offset = out->tell() - static_cast<std::int64_t>(movie_size_position) - 4;
        ASSERT(0 <= chunk_offset && chunk_offset <= UINT32_MAX);
        chunk_index.push_back({.chunk_id = AUDIO_CHUNK_TAG, .flags = 0, .offset = static_cast<std::uint32_t>(chunk_offset), .size = audio_bytes});
    }
    out->write_uint32(AUDIO_CHUNK_TAG);
    out->write_uint32(audio_bytes);
    auto& entry = audio_indexes.back();
    entry.entries.push_back({.offset = 0, .size = 0});
    auto const frame_offset = out->tell() - static_cast<std::int64_t>(entry.position);
    ASSERT(0 <= frame_offset && frame_offset <= UINT32_MAX);
    entry.entries.back() = {.offset = static_cast<std::uint32_t>(frame_offset), .size = audio_bytes};
    entry.entry_count += buffered_audio_samples;
    out->write(audio_samples.data(), audio_bytes, 1);
    auto const flushed = flushed_audio_samples + buffered_audio_samples;
    buffered_audio_samples = 0;
    flushed_audio_samples = flushed;
}

void AviVideoExport::finish() {
    while (encode_queue.size() != 0) {
        drain_queue(true, 0x7fffffff);
    }
    idle_jobs.clear();
    if (file == nullptr) {
        aborted = false;
        return;
    }
    if (buffered_audio_samples >= 1) {
        write_audio();
    }
    finish_riff();
    auto* const out = file.get();
    auto const end_position = out->tell();
    out->seek(static_cast<std::int64_t>(video_length_position), engine::SeekOrigin::begin);
    out->write_uint32(static_cast<std::uint32_t>(frame_count));
    out->seek(static_cast<std::int64_t>(opendml_frame_count_position), engine::SeekOrigin::begin);
    out->write_uint32(static_cast<std::uint32_t>(frame_count));
    out->seek(static_cast<std::int64_t>(audio_length_position), engine::SeekOrigin::begin);
    out->write_uint32(static_cast<std::uint32_t>(flushed_audio_samples));
    out->seek(end_position, engine::SeekOrigin::begin);
    auto const video_index_count = static_cast<std::uint64_t>(video_indexes.size());
    ASSERT(video_index_count < 0x7fffffffu);
    auto resume_position = out->tell();
    out->seek(static_cast<std::int64_t>(video_index_count_position), engine::SeekOrigin::begin);
    out->write_uint32(static_cast<std::uint32_t>(video_index_count));
    out->seek(resume_position, engine::SeekOrigin::begin);
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(video_index_count); ++index) {
        auto const& entry = video_indexes[index];
        auto const chunk_position = out->tell();
        out->write_uint32(four_character_code("ix00"));
        out->write_uint32(0);
        out->write_uint16(STANDARD_INDEX_LONGS);
        out->write_byte(0);
        out->write_byte(1);
        ASSERT(entry.entries.size() < INT32_MAX);
        out->write_uint32(static_cast<std::uint32_t>(entry.entries.size()));
        out->write_uint32(!compressed_frames ? UNCOMPRESSED_VIDEO_CHUNK_TAG : COMPRESSED_VIDEO_CHUNK_TAG);
        out->write_uint64(entry.position);
        out->write_uint32(0);
        write_stream_index_entries(out, entry);
        auto const chunk_end = out->tell();
        out->seek(chunk_position + 4, engine::SeekOrigin::begin);
        auto const chunk_size = static_cast<std::uint64_t>(chunk_end - chunk_position);
        ASSERT(static_cast<std::int64_t>(chunk_size) < static_cast<std::int64_t>(0x80000000ull));
        out->write_uint32(static_cast<std::uint32_t>(chunk_size) - 8);
        out->seek(static_cast<std::int64_t>(video_index_entries_position) + static_cast<std::int64_t>(index << 4), engine::SeekOrigin::begin);
        out->write_uint64(static_cast<std::uint64_t>(chunk_position));
        out->write_uint32(static_cast<std::uint32_t>(chunk_size));
        out->write_uint32(static_cast<std::uint32_t>(entry.entry_count));
        out->seek(chunk_end, engine::SeekOrigin::begin);
    }
    auto const audio_index_count = static_cast<std::uint64_t>(audio_indexes.size());
    ASSERT(audio_index_count < 0x7fffffffu);
    resume_position = out->tell();
    out->seek(static_cast<std::int64_t>(audio_index_count_position), engine::SeekOrigin::begin);
    out->write_uint32(static_cast<std::uint32_t>(audio_index_count));
    out->seek(resume_position, engine::SeekOrigin::begin);
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(audio_index_count); ++index) {
        auto const& entry = audio_indexes[index];
        auto const chunk_position = out->tell();
        out->write_uint32(four_character_code("ix01"));
        out->write_uint32(0);
        out->write_uint16(STANDARD_INDEX_LONGS);
        out->write_byte(0);
        out->write_byte(1);
        ASSERT(entry.entries.size() < INT32_MAX);
        out->write_uint32(static_cast<std::uint32_t>(entry.entries.size()));
        out->write_uint32(AUDIO_CHUNK_TAG);
        out->write_uint64(entry.position);
        out->write_uint32(0);
        write_stream_index_entries(out, entry);
        auto const chunk_end = out->tell();
        out->seek(chunk_position + 4, engine::SeekOrigin::begin);
        auto const chunk_size = static_cast<std::uint64_t>(chunk_end - chunk_position);
        ASSERT(static_cast<std::int64_t>(chunk_size) < static_cast<std::int64_t>(0x80000008ull));
        out->write_uint32(static_cast<std::uint32_t>(chunk_size) - 8);
        out->seek(static_cast<std::int64_t>(audio_index_entries_position) + static_cast<std::int64_t>(index << 4), engine::SeekOrigin::begin);
        out->write_uint64(static_cast<std::uint64_t>(chunk_position));
        out->write_uint32(static_cast<std::uint32_t>(chunk_size));
        out->write_uint32(static_cast<std::uint32_t>(entry.entry_count));
        out->seek(chunk_end, engine::SeekOrigin::begin);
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
    second_field_pending = false;
    frame_requested = false;
    aborted = false;
}

}
