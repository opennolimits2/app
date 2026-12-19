#pragma once


#include <cstddef>
#include <memory>
#include <vector>

namespace nolimits {
struct SupportBeam;

struct SupportsBuffer {
    std::vector<std::unique_ptr<SupportBeam>> original_beams;

    SupportsBuffer() = default;
    SupportsBuffer(SupportsBuffer const&) = delete;
    SupportsBuffer& operator=(SupportsBuffer const&) = delete;
    ~SupportsBuffer();
};
}
