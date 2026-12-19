#pragma once

#include "engine/background_job.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/video_export_encoder.hpp"
#include "nolimits/video_export_interface.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct MovVideoExport : VideoExportInterface {
    std::vector<MovChunk> video_chunks;
    std::vector<MovChunk> audio_chunks;
    std::uint64_t movie_data_position;
    std::uint64_t wide_atom_position;
    std::vector<std::uint32_t> video_frame_sizes;
    std::int32_t frame_count;
    float pixel_aspect;

    MovVideoExport(FrameFormat frame_format_type, float quality);
    ~MovVideoExport() override;
    bool swapped_channels_for(bool swapped) const override;
    bool adjust_size(std::int32_t* frame_width, std::int32_t* frame_height, VideoInterlaceMode interlaced) const override;
    char const* extension() const override;
    bool begin(engine::FilePath const* file_path, std::int32_t frame_width, std::int32_t frame_height, std::int32_t frame_rate_choice,
               VideoInterlaceMode interlaced, float aspect, bool swapped) override;
    void finish() override;
    std::int32_t recorded_frame_count() const override;
    void write_audio() override;
    void write_frame_data(engine::File* output, std::vector<std::uint8_t> const* data) override;

private:
    static void write_identity_matrix(engine::File* out);
    static void merge_contiguous_chunks(std::vector<MovChunk>& chunks);
    static void write_string_with_length(engine::File* out, char const* text, std::size_t length);
    static void collect_chunk_runs(std::vector<MovChunk> const& chunks, std::vector<MovChunk>& runs);
};
}
