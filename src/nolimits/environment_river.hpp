#pragma once

namespace nolimits {
struct EnvironmentRiver {
    float start_azimuth = 0;
    float start_width = 40;
    float end_azimuth = 0;
    float end_width = 40;
    float shore_slope = 0.8f;

    bool is_valid() const;
};
}
