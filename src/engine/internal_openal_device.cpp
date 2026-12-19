#include "engine/internal_openal_device.hpp"

#include "engine/internal_openal_implementation.hpp"

#include <memory>

namespace engine {
InternalOpenAlImplementation* InternalOpenAlDevice::open(bool loopback) {
    if (implementation != nullptr) {
        return nullptr;
    }
    implementation = std::make_unique<InternalOpenAlImplementation>();
    auto* const created = implementation.get();
    opened = false;
    created->loopback = loopback;
    created->mixer = SoundMixer::acquire(loopback, 0xac44);
    if (created->mixer != nullptr && !created->mixer->initialize()) {
        created->mixer.reset();
    }
    if (created->mixer != nullptr) {
        return created;
    }
    implementation.reset();
    return nullptr;
}
}
