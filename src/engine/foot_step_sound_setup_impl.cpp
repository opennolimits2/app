#include "engine/foot_step_sound_setup_impl.hpp"

#include "engine/foot_step_sound_file.hpp"
#include "engine/foot_step_sound_setup.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
FootStepSoundSetupImpl::FootStepSoundSetupImpl(std::int32_t material_id, FootStepSoundFile const* source) : FootStepSoundSetup(material_id) {
    for (std::size_t index = 0; index != files.size(); ++index) {
        files[index].copy_identity(source[index]);
    }
}

FilePath const* FootStepSoundSetupImpl::sound_path(std::int32_t index) {
    return &files[index].path;
}

bool FootStepSoundSetupImpl::has_same_paths(FootStepSoundFile const* sorted) const {
    for (std::size_t index = 0; index != files.size(); ++index) {
        if (files[index].path.text != sorted[index].path.text) {
            return false;
        }
    }
    return true;
}
}
