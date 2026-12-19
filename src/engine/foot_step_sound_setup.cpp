#include "engine/foot_step_sound_setup.hpp"

#include "engine/engine_initialization.hpp"
#include "engine/foot_step_sound_file.hpp"
#include "engine/foot_step_sound_file_less.hpp"
#include "engine/foot_step_sound_setup_impl.hpp"
#include "engine/log_function.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

namespace engine {
namespace {
constexpr std::size_t SLOT_COUNT = 0x100;
constexpr std::int32_t REQUIRED_SOUND_COUNT = 4;
constexpr std::int32_t FIRST_MATERIAL = 1;
}

std::shared_ptr<FootStepSoundSetup> FootStepSoundSetup::for_material(std::int32_t material) {
    auto const index = static_cast<std::uint32_t>(material - 1);
    if (index > 0xff) {
        return {};
    }
    return std::static_pointer_cast<FootStepSoundSetup>(parallel_transparent_processing->slots[index].lock());
}

void for_each_foot_step_sound_setup(std::function<void(std::shared_ptr<FootStepSoundSetup> const&)> const& visitor) {
    if (parallel_transparent_processing == nullptr) {
        return;
    }
    for (std::size_t index = 0; index != SLOT_COUNT; ++index) {
        auto const setup = std::static_pointer_cast<FootStepSoundSetup>(parallel_transparent_processing->slots[index].lock());
        if (setup) {
            visitor(setup);
        }
    }
}

FootStepSoundSetup::FootStepSoundSetup(std::int32_t material_id) : material(material_id) {
}

FootStepSoundSetup::~FootStepSoundSetup() {
    auto* const registry = parallel_transparent_processing.get();
    auto const index = static_cast<std::uint32_t>(material - FIRST_MATERIAL);
    if (index <= 0xff && registry != nullptr) {
        auto& slot = registry->slots[index];
        if (slot.expired()) {
            slot.reset();
        }
    }
    for (auto& sound : sounds) {
        sound.reset();
    }
}

std::shared_ptr<FootStepSoundSetup> foot_step_sound_setup(std::int32_t count, FilePath const* sounds) {
    std::shared_ptr<FootStepSoundSetup> result;
    std::array<FootStepSoundFile, 4> files;
    auto const complete = count == REQUIRED_SOUND_COUNT && !sounds[0].text.empty() && !sounds[1].text.empty() && !sounds[2].text.empty() &&
                          !sounds[3].text.empty();
    if (!complete) {
        log_warning("Must be %d footstep sounds\n", REQUIRED_SOUND_COUNT);
        return result;
    }
    for (std::size_t index = 0; index != files.size(); ++index) {
        auto& file = files[index];
        file.resolve(&sounds[index]);
        auto known = false;
        for (std::size_t slot = 0; slot != SLOT_COUNT && !known; ++slot) {
            auto const locked = parallel_transparent_processing->slots[slot].lock();
            if (!locked) {
                continue;
            }
            auto* const setup = static_cast<FootStepSoundSetupImpl*>(locked.get());
            if (setup == nullptr) {
                continue;
            }
            auto const* const candidate = setup->sound_path(static_cast<std::int32_t>(index));
            if (candidate->text == file.path.text) {
                file.copy_identity(setup->files[index]);
                known = true;
            }
        }
        if (known) {
            continue;
        }
        file.measure();
        for (std::size_t slot = 0; slot != SLOT_COUNT; ++slot) {
            auto const locked = parallel_transparent_processing->slots[slot].lock();
            if (!locked) {
                continue;
            }
            auto* const setup = static_cast<FootStepSoundSetupImpl*>(locked.get());
            if (setup == nullptr) {
                continue;
            }
            if (setup->files[index].same_file_as(file)) {
                file.copy_identity(setup->files[index]);
                break;
            }
        }
    }
    std::sort(files.begin(), files.end(), FootStepSoundFileLess{});
    for (std::size_t slot = 0; slot != SLOT_COUNT; ++slot) {
        auto const locked = parallel_transparent_processing->slots[slot].lock();
        if (!locked) {
            continue;
        }
        auto* const setup = static_cast<FootStepSoundSetupImpl*>(locked.get());
        if (setup != nullptr && setup->has_same_paths(files.data())) {
            return std::static_pointer_cast<FootStepSoundSetup>(locked);
        }
    }
    for (std::size_t slot = 0; slot != SLOT_COUNT; ++slot) {
        auto& weak = parallel_transparent_processing->slots[slot];
        if (!weak.expired()) {
            continue;
        }
        auto created = std::make_shared<FootStepSoundSetupImpl>(static_cast<std::int32_t>(slot) + FIRST_MATERIAL, files.data());
        weak = created;
        return created;
    }
    return result;
}
}
