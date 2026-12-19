#pragma once

#include "engine/file_path.hpp"
#include "engine/sound_mixer.hpp"
#include "engine/sound_mixer_buffer.hpp"
#include "engine/sound_mixer_source.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct InternalOpenAlImplementation {
    std::shared_ptr<SoundMixer> mixer;
    InternalOpenAlImplementation* current_context = nullptr;
    bool loopback = false;
    std::array<std::unique_ptr<SoundMixerSource>, 0x100> sources;
    std::vector<IntrusivePointer<RefObject>> buffers;

    InternalOpenAlImplementation() = default;
    ~InternalOpenAlImplementation();
    InternalOpenAlImplementation(InternalOpenAlImplementation const&) = delete;
    InternalOpenAlImplementation& operator=(InternalOpenAlImplementation const&) = delete;

    SoundMixerSource* named_source(std::uint32_t name) const;
    SoundMixerBuffer* named_buffer(std::uint32_t name) const;
};
}
