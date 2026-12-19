#include "engine/internal_openal_implementation.hpp"

#include <cstdint>
#include <memory>

namespace engine {
InternalOpenAlImplementation::~InternalOpenAlImplementation() {
    if (mixer != nullptr) {
        for (auto& source : sources) {
            source.reset();
        }
        buffers.clear();
        mixer->stop_backend();
        mixer.reset();
    }
}

SoundMixerSource* InternalOpenAlImplementation::named_source(std::uint32_t name) const {
    if (name - 1 > sources.size() - 1) {
        return nullptr;
    }
    return sources[name - 1].get();
}

SoundMixerBuffer* InternalOpenAlImplementation::named_buffer(std::uint32_t name) const {
    if (name == 0) {
        return nullptr;
    }
    if (static_cast<std::uint64_t>(name) > buffers.size()) {
        return nullptr;
    }
    return static_cast<SoundMixerBuffer*>(buffers[name - 1].get());
}
}
