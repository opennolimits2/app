#pragma once

#include "engine/background_job.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/video_export_encoder.hpp"
#include "nolimits/video_export_interface.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct AviVideoExport : VideoExportInterface {
    std::uint64_t riff_position;
    std::int32_t riff_index;
    std::int32_t first_riff_frame_count;
    std::uint64_t header_frame_count_position;
    std::int32_t frame_count;
    std::uint64_t opendml_frame_count_position;
    std::uint64_t video_index_count_position;
    std::uint64_t video_index_entries_position;
    std::uint64_t audio_index_count_position;
    std::uint64_t audio_index_entries_position;
    std::vector<AviStreamIndex> video_indexes;
    std::vector<AviStreamIndex> audio_indexes;
    std::uint64_t riff_size_position;
    std::uint64_t video_length_position;
    std::uint64_t movie_size_position;
    std::uint64_t audio_length_position;
    std::vector<AviChunkIndexEntry> chunk_index;
    bool compressed_frames;

    AviVideoExport(FrameFormat frame_format_type, float quality);
    ~AviVideoExport() override;
    void reset();
    bool adjust_size(std::int32_t* frame_width, std::int32_t* frame_height, VideoInterlaceMode interlaced) const override;
    char const* extension() const override;
    bool begin(engine::FilePath const* file_path, std::int32_t frame_width, std::int32_t frame_height, std::int32_t frame_rate_choice,
               VideoInterlaceMode interlaced, float aspect, bool swapped) override;
    void finish() override;
    std::int32_t recorded_frame_count() const override;
    void write_audio() override;
    void write_frame_data(engine::File* output, std::vector<std::uint8_t> const* data) override;
    bool has_space_for(bool* starts_new_riff, std::int32_t size);
    void finish_riff();
    void begin_riff();

private:
    static void write_stream_index_entries(engine::File* out, AviStreamIndex const& entry);
};
}
