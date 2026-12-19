#include "engine/lightwave/key_lws3.hpp"

#include <cmath>

namespace engine::lightwave {
namespace {
double interpolate(Key_LWS3 const& previous, Key_LWS3 const& next, double next_time, double time) {
    auto const offset = time - previous.time;
    if (!(offset >= 0.0)) {
        return previous.value;
    }
    auto const span = next_time - previous.time;
    if (offset > span) {
        return next.value;
    }
    auto const factor = offset / span;
    return previous.value * (1.0 - factor) + factor * next.value;
}
}

double Key_LWS3::between(Key_LWS3 const& next, double next_time, double at_time) const {
    if (std::fabs(next_time - time) > 0x1p-22) {
        return interpolate(*this, next, next_time, at_time);
    }
    return value;
}
}
