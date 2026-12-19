#pragma once

#include <cstdint>

namespace cDsp {

template <typename Sample>
struct cSoundBuffer {
    virtual ~cSoundBuffer() = default;
    virtual std::uint32_t get_frame_count() const = 0;
    virtual std::uint32_t get_channel_count() const = 0;
    virtual Sample* get_first_channel() const = 0;
    virtual Sample* get_second_channel() const = 0;
};

}
