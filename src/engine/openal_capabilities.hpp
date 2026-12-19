#pragma once

#include <cstdint>
#include <vector>

namespace engine {
struct DeviceRequest;
struct OpenAlCapabilities;

struct OpenAlCapabilities {
    bool static_buffer = false;
    bool efx = false;
    bool asa = false;
    bool hrtf = false;
    bool loopback = false;
    std::int32_t efx_major_version = 0;
    std::int32_t efx_minor_version = 0;
    std::int32_t efx_maximum_auxiliary_sends = 0;

    static OpenAlCapabilities& instance();
    std::vector<std::int32_t> context_attributes(DeviceRequest const& request) const;
};
}
