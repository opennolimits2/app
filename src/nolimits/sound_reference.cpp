#include "nolimits/sound_reference.hpp"

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/vector.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/park.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rc_sound_loading.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
SoundReference::~SoundReference() {
    reset();
}

void SoundReference::reset() {
    if (sound == nullptr) {
        return;
    }
    sound->stop_immediately();
    sound.reset();
}

void SoundReference::store_positions(float radius, std::size_t count, engine::Vector3<float> const* positions) const {
    if (sound == nullptr) {
        return;
    }
    sound->store_positions(radius, count, positions);
}

void SoundReference::set_position(engine::Vector3<float> const& position) const {
    auto* const placed = sound.get();
    if (placed == nullptr) {
        return;
    }
    if (placed->position.x == position.x && placed->position.y == position.y && placed->position.z == position.z) {
        return;
    }
    placed->position = position;
    placed->mark_changed(SoundChange::positions);
}

namespace {
constexpr RCSoundOption extension_search_options = RCSoundOption::search_extension;
}

void SoundReference::place_zoned(float radius, std::size_t count) const {
    auto* placed = sound.get();
    if (placed == nullptr) {
        return;
    }
    placed->store_positions(radius, count, nullptr);
    placed = sound.get();
    if (placed == nullptr) {
        return;
    }
    placed->zone_environment();
}

void SoundReference::make_onboard_relative() const {
    auto* const onboard = sound.get();
    if (onboard == nullptr) {
        return;
    }
    if (!onboard->relative) {
        onboard->relative = true;
        onboard->mark_changed(SoundChange::relative);
    }
    if (onboard->environment_mode != EnvironmentMode::ambient) {
        onboard->environment_mode = EnvironmentMode::ambient;
        onboard->mark_changed(SoundChange::environment_mode);
    }
}

void SoundReference::load_station_sound(engine::JobState* job, engine::FilePath const& path, std::size_t car_count, float volume,
                                        EnvironmentMode environment_mode) {
    RCSoundOption const options = extension_search_options;
    install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, volume, 2.0f, 4.0f));
    auto* const placed = sound.get();
    if (placed == nullptr) {
        return;
    }
    placed->store_positions(0.7f, car_count, nullptr);
    if (placed->environment_mode == environment_mode) {
        return;
    }
    placed->environment_mode = environment_mode;
    placed->mark_changed(SoundChange::environment_mode);
}

void SoundReference::configure_group_sound() const {
    auto* const configured = sound.get();
    if (configured == nullptr) {
        return;
    }
    configured->zone_environment();
    configured->set_start_position_locked(false);
}
}
