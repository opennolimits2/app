#pragma once

#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rc_sound_layer.hpp"

#include <cstddef>
#include <memory>
#include <vector>

namespace nolimits {
struct SoundReference {
    std::shared_ptr<RCSound> sound;

    void start_immediately() const {
        if (sound != nullptr) {
            sound->start_immediately();
        }
    }

    void stop_immediately() const {
        if (sound != nullptr) {
            sound->stop_immediately();
        }
    }

    SoundReference() = default;
    SoundReference(SoundReference&& other) noexcept = default;
    SoundReference(SoundReference const&) = delete;
    SoundReference& operator=(SoundReference const&) = delete;
    ~SoundReference();

    void reset();
    void install(std::shared_ptr<RCSound> loaded) {
        sound.swap(loaded);
    }
    void store_positions(float radius, std::size_t count, engine::Vector3<float> const* positions) const;
    void set_position(engine::Vector3<float> const& position) const;
    void place_on_positions(float radius, std::vector<engine::Vector3<float>> const& positions) const;
    void place_at_position(engine::Vector3<float> const& position) const;
    void load_path_sound(engine::JobState* job, engine::FilePath const& path, float volume, float reference_distance, float maximum_distance,
                         std::vector<engine::Vector3<float>> const& positions);
    void prepare_switch_sound() const;
    void place_zoned_at(engine::Vector3<float> const& position) const;
    void place_zoned(float radius, std::size_t count) const;
    void make_onboard_relative() const;
    void load_station_sound(engine::JobState* job, engine::FilePath const& path, std::size_t car_count, float volume, EnvironmentMode environment_mode);
    void configure_group_sound() const;
};
}
