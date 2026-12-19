#pragma once

#include "engine/file_path.hpp"
#include "engine/foot_step_sound.hpp"
#include "engine/vector.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rc_sound_layer.hpp"

#include <memory>

namespace nolimits {
struct RCFootStepSound : engine::FootStepSound {
    std::shared_ptr<RCSound> sound;

    explicit RCFootStepSound(std::shared_ptr<RCSound> const& source);
    void play(float new_volume) override;
};
}
