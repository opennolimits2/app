#pragma once

#include "engine/file_path.hpp"
#include "engine/foot_step_sound.hpp"
#include "engine/md5.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

namespace engine {

struct File;

inline constexpr std::int32_t FOOT_STEP_SOUND_COUNT = 4;

struct FootStepSoundSetup {
    std::array<std::unique_ptr<FootStepSound>, FOOT_STEP_SOUND_COUNT> sounds;
    std::int32_t material = 0;

    explicit FootStepSoundSetup(std::int32_t material_id);
    virtual FilePath const* sound_path(std::int32_t index) = 0;
    virtual ~FootStepSoundSetup();

    static std::shared_ptr<FootStepSoundSetup> for_material(std::int32_t material);
};

std::shared_ptr<FootStepSoundSetup> foot_step_sound_setup(std::int32_t count, FilePath const* sounds);
void for_each_foot_step_sound_setup(std::function<void(std::shared_ptr<FootStepSoundSetup> const&)> const& visitor);
}
