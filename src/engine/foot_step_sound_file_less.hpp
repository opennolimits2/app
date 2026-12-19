#pragma once

#include "engine/foot_step_sound_file.hpp"

namespace engine {
struct FootStepSoundFileLess {
    bool operator()(FootStepSoundFile const& first, FootStepSoundFile const& second) const;
};
}
