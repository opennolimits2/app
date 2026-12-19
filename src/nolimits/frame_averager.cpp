#include "nolimits/frame_averager.hpp"

#include "nolimits/main_run.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

namespace nolimits {
FrameAverager::FrameAverager() {
    generate_poisson_disc_samples(50, samples, 1.0f);
}

std::unique_ptr<FrameAverager>& FrameAverager::instance_owner() {
    static std::unique_ptr<FrameAverager> averager;
    return averager;
}

FrameAverager* FrameAverager::instance() {
    return instance_owner().get();
}
}
