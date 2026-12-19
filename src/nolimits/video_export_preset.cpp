#include "nolimits/setup_dialog.hpp"

#include "nolimits/main.hpp"

#include <cstdint>

namespace nolimits {
void VideoExportPreset::assign_size(std::int32_t new_width, std::int32_t new_height) {
    width = new_width;
    height = new_height;
}

void VideoExportPreset::assign_dvd(char const* new_name, std::int32_t new_height, VideoInterlaceMode new_interlace, float new_aspect,
                                   std::int32_t new_frame_rate) {
    name.assign(new_name);
    assign_size(720, new_height);
    interlace = new_interlace;
    aspect = new_aspect;
    frame_rate = new_frame_rate;
}

void VideoExportPreset::assign_high_definition(char const* new_name, std::int32_t new_width, std::int32_t new_height, bool new_high_resolution) {
    name.assign(new_name);
    assign_size(new_width, new_height);
    aspect = 1.0f;
    high_resolution = new_high_resolution;
}

void VideoExportPreset::assign_equirectangular(char const* new_name, std::int32_t new_width, std::int32_t new_height) {
    name.assign(new_name);
    assign_size(new_width, new_height);
    aspect = 1.0f;
    frame_rate = 3;
    high_resolution = true;
    interlace = VideoInterlaceMode::progressive;
    video_type = VideoExportType::equirectangular_360;
}

void VideoExportPreset::append_frame_rate(char const* suffix, std::int32_t new_frame_rate) {
    name.append(suffix);
    frame_rate = new_frame_rate;
    interlace = VideoInterlaceMode::progressive;
}

void VideoExportPreset::append_high_definition_frame_rate(VideoExportPresetId preset_index) {
    switch (preset_index) {
    case VideoExportPresetId::hd_720_24p:
    case VideoExportPresetId::hd_1080_24p:
    case VideoExportPresetId::wqhd_1440_24p:
    case VideoExportPresetId::uhd_2160_24p:
        append_frame_rate(" 24p", 8);
        return;
    case VideoExportPresetId::hd_720_25p:
    case VideoExportPresetId::hd_1080_25p:
    case VideoExportPresetId::wqhd_1440_25p:
    case VideoExportPresetId::uhd_2160_25p:
        append_frame_rate(" 25p", 2);
        return;
    case VideoExportPresetId::hd_720_30p:
    case VideoExportPresetId::hd_1080_30p:
    case VideoExportPresetId::wqhd_1440_30p:
    case VideoExportPresetId::uhd_2160_30p:
        append_frame_rate(" 30p", 3);
        return;
    case VideoExportPresetId::hd_1080_50p:
        append_frame_rate(" 50p", 6);
        return;
    case VideoExportPresetId::hd_1080_60p:
        append_frame_rate(" 60p", 9);
        return;
    default:
        return;
    }
}
}
