#include "engine/lightwave/envelope_lws3.hpp"

#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/lightwave/key_lws3.hpp"
#include "engine/lightwave/lightwave_scene_conversion.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::lightwave {
double Envelope_LWS3::value(double time) const {
    auto const count = key_count;
    if (count < 1) {
        return 0.0;
    }
    auto const* first = keys.data();
    if (first->time > time) {
        return first->between(*first, first->time, time);
    }
    for (std::int32_t index = 0; index + 1 < count; ++index) {
        auto const& current = keys[index];
        auto const& next = keys[index + 1];
        auto const next_time = next.time;
        if (next_time > time) {
            return current.between(next, next_time, time);
        }
    }
    auto const& last = keys[count - 1];
    return last.between(last, last.time, time);
}

Envelope_LWS3::Envelope_LWS3(std::int32_t channel) : channel(channel) {}

void Envelope_LWS3::allocate_keys(std::int32_t count) {
    if (key_count == count) {
        return;
    }
    keys.clear();
    if (count >= 1) {
        keys.resize(static_cast<std::size_t>(static_cast<std::uint32_t>(count)));
    }
    key_count = count;
}

std::uint32_t Envelope_LWS3::key_total() const {
    if (key_count < 1) {
        return 0;
    }
    return static_cast<std::uint32_t>(key_count);
}
}

namespace engine {
float lightwave::Envelope_LWS3::first_key_value() const {
    return static_cast<float>(keys[0].value);
}
}
