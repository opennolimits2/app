#include "engine/sound_mixer_buffer.hpp"

#include "engine/scalar_math.hpp"
#include "engine/sound_mixer.hpp"

#include <cstdint>
#include <memory>

namespace engine {
namespace {
constexpr std::int32_t sixteen_bits = 0x10;
}

SoundMixerBuffer::SamplePair SoundMixerBuffer::read_sample_pair(std::uint32_t position) const {
    auto const* const base = data.data();
    std::uint32_t left;
    std::uint32_t right;
    if (bits == sixteen_bits) {
        if (channels == 2) {
            auto const* const address = base + static_cast<std::uint64_t>(position << 1) * 2;
            left = load_unsigned_16(address);
            right = load_unsigned_16(address + 2);
        } else {
            left = load_unsigned_16(base + static_cast<std::uint64_t>(position) * 2);
            right = left;
        }
    } else if (channels == 2) {
        auto const* const address = base + static_cast<std::uint64_t>(position << 1);
        left = static_cast<std::uint32_t>(address[0]) << 8;
        right = static_cast<std::uint32_t>(address[1]) << 8;
    } else {
        left = static_cast<std::uint32_t>(base[position]) << 8;
        right = left;
    }
    return {.left = static_cast<std::int16_t>(left), .right = static_cast<std::int16_t>(right)};
}

SoundMixerBuffer::SoundMixerBuffer(std::weak_ptr<SoundMixer> const& owner) : mixer(owner) {}
}
