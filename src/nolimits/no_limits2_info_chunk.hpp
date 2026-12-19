#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/version_number.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::FilePath;

struct NoLimits2InfoChunk : ChunkedFileChunk {
    VersionNumber version;
    std::string author;
    std::string description;
    FilePath preview_image;
    FilePath environment;
    std::int32_t selected_coaster_index = -1;
    bool loading_panel_at_bottom = false;
    bool date_override_enabled = false;
    std::uint32_t override_month = 0;
    std::uint32_t override_day = 0;
    std::uint32_t override_hour = 0;
    std::uint32_t override_minute = 0;
    bool weather_override_enabled = false;
    float override_rain = 0;
    float override_snow = 0;
    float override_wind = 0;
    float override_fog = 0;
    float override_cloud = 0;
    float override_overcast = 0;
    float override_thunder = 0;
    bool initial_position_enabled = false;
    engine::Vector3<float> initial_position;
    float initial_yaw = 0;
    float initial_pitch = 0;
    std::uint32_t initial_view = 0;
    std::uint8_t reserved = 0;

    NoLimits2InfoChunk();
    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
