#pragma once

#include "engine/av_stream.hpp"
#include "engine/file_path.hpp"
#include "engine/mutex.hpp"
#include "engine/openal/openal.hpp"
#include "engine/sound_file.hpp"
#include "engine/sound_layer.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {
struct EnvironmentEffects {
    std::vector<openal::ALuint> sources;
    openal::ALuint effect_slot = 0;
    openal::ALuint effect = 0;
    openal::ALuint filter = 0;
    bool efx_available = false;

    explicit EnvironmentEffects(std::vector<openal::ALuint> const& source_names);
    EnvironmentEffects(EnvironmentEffects const&) = delete;
    EnvironmentEffects& operator=(EnvironmentEffects const&) = delete;
    ~EnvironmentEffects();
    void release_effects();
    void apply_to_source(openal::ALuint source, float direct, float first_send, float second_send) const;
    void apply_preset(EnvironmentPreset preset) const;
    bool create_effect_objects();

private:
    static float gain_to_decibels(float gain);
    static char const* error_text(openal::ALenum error, std::array<char, 100>& buffer);
};
}
