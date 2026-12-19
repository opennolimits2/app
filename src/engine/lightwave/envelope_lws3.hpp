#pragma once

#include "engine/lightwave/key_lws3.hpp"

#include <cstdint>
#include <map>
#include <vector>

namespace engine::lightwave {
enum class EnvelopeBehavior_LWS3 {
    reset = 0,
    constant = 1,
    repeat = 2,
    oscillate = 3,
    offset_repeat = 4,
    linear = 5,
};

struct Envelope_LWS3 {
    std::int32_t channel = 0;
    std::int32_t key_count = 0;
    std::vector<Key_LWS3> keys;
    EnvelopeBehavior_LWS3 pre_behavior = EnvelopeBehavior_LWS3::constant;
    EnvelopeBehavior_LWS3 post_behavior = EnvelopeBehavior_LWS3::constant;

    double value(double time) const;

    explicit Envelope_LWS3(std::int32_t channel);
    Envelope_LWS3(Envelope_LWS3 const&) = delete;
    Envelope_LWS3& operator=(Envelope_LWS3 const&) = delete;
    void allocate_keys(std::int32_t count);
    std::uint32_t key_total() const;
    float first_key_value() const;
};
}
