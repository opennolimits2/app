#include "nolimits/foot_step_sound_loading.hpp"

#include "engine/file_path.hpp"
#include "engine/foot_step_sound_setup.hpp"
#include "engine/job_state.hpp"
#include "nolimits/main.hpp"
#include "nolimits/rc_foot_step_sound.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rc_sound_loading.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

namespace nolimits {
namespace {

void load_missing_sounds(engine::JobState* job, std::shared_ptr<engine::FootStepSoundSetup> const& setup) {
    for (std::int32_t index = 0; index != engine::FOOT_STEP_SOUND_COUNT; ++index) {
        if (setup->sounds[static_cast<std::size_t>(index)] != nullptr) {
            continue;
        }
        if (setup->sound_path(index)->text.empty()) {
            continue;
        }
        auto* const layer = RCSoundLayer::instance();
        RCSoundOption const options{};
        auto loaded = layer->load_sound(job, setup->sound_path(index), &options, 0.4f, 1.0f,
                                        1.0f);
        if (!loaded) {
            continue;
        }
        setup->sounds[static_cast<std::size_t>(index)] = std::make_unique<RCFootStepSound>(loaded);
    }
}
}

void load_missing_foot_step_sounds(engine::JobState* job) {
    engine::for_each_foot_step_sound_setup([job](std::shared_ptr<engine::FootStepSoundSetup> const& setup) { load_missing_sounds(job, setup); });
}

void release_all_foot_step_sounds() {
    engine::for_each_foot_step_sound_setup([](std::shared_ptr<engine::FootStepSoundSetup> const& setup) {
        for (auto& sound : setup->sounds) {
            sound.reset();
        }
    });
}
}
