#pragma once

#include "engine/file_path.hpp"
#include "engine/foot_step_sound_file.hpp"
#include "engine/foot_step_sound_setup.hpp"

#include <array>
#include <cstdint>

namespace engine {
struct FootStepSoundSetupImpl : FootStepSoundSetup {
    std::array<FootStepSoundFile, 4> files;

    FootStepSoundSetupImpl(std::int32_t material_id, FootStepSoundFile const* source);
    FilePath const* sound_path(std::int32_t index) override;
    bool has_same_paths(FootStepSoundFile const* sorted) const;
};
}
