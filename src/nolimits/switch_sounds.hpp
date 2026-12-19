#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "nolimits/device.hpp"
#include "nolimits/sound_reference.hpp"
#include "nolimits/track_trigger.hpp"

#include <array>

namespace nolimits {
struct SwitchSounds {
    std::array<SoundReference, 2> references;
    explicit SwitchSounds(engine::JobState* job);
    ~SwitchSounds();
    void place(engine::Matrix4x3rm<double> const& frame) const;
};
}
