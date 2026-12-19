#include "engine/foot_step_sound_file_less.hpp"

#include "engine/foot_step_sound_file.hpp"

namespace engine {
bool FootStepSoundFileLess::operator()(FootStepSoundFile const& first, FootStepSoundFile const& second) const {
    return first.path.text < second.path.text;
}
}
