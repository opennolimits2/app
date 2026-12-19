#include "engine/sound_layer.hpp"

#include "engine/semaphore.hpp"
#include "engine/sound_layer_impl.hpp"

#include <algorithm>
#include <array>
#include <memory>

namespace engine {
std::unique_ptr<SoundLayer>& SoundLayer::instance_owner() {
    static std::unique_ptr<SoundLayer> layer;
    return layer;
}

SoundLayer* SoundLayer::instance() {
    return instance_owner().get();
}

SoundLockScope::~SoundLockScope() {
    if (lock != nullptr) {
        lock->unlock();
    }
}
}
