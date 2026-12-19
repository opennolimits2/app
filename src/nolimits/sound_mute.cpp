#include "nolimits/sound_mute.hpp"

namespace nolimits {
SoundMute& SoundMute::instance() {
    static SoundMute mute;
    return mute;
}

void SoundMute::begin() {
    lock.lock();
    if (count++ == 0) {
        if (release_requested.load(std::memory_order_acquire)) {
            release_requested.store(false, std::memory_order_release);
        } else if (auto* const layer = engine::SoundLayer::instance(); layer != nullptr) {
            engine::SoundLockScope scope;
            saved_gains = layer->master_gains(scope.lock);
            layer->set_master_gains(scope.lock, {});
            muted = true;
        }
    }
    lock.unlock();
}

void SoundMute::end() {
    lock.lock();
    if (--count == 0) {
        release_requested.store(true, std::memory_order_release);
    }
    lock.unlock();
}

void SoundMute::update() {
    if (!release_requested.load(std::memory_order_acquire)) {
        return;
    }
    lock.lock();
    if (release_requested.load(std::memory_order_acquire)) {
        auto* const layer = engine::SoundLayer::instance();
        if (sync_object == nullptr) {
            sync_object.reset(new engine::SoundLayerSyncObject);
            if (layer != nullptr) {
                {
                    engine::SoundLockScope scope;
                    layer->sync(scope.lock, sync_object.get());
                }
                layer->process_pending_commands();
            }
        } else if (sync_object->synced.load(std::memory_order_acquire) || layer == nullptr) {
            sync_object.reset(nullptr);
            release_requested.store(false, std::memory_order_release);
            if (muted) {
                if (layer != nullptr) {
                    engine::SoundLockScope scope;
                    layer->set_master_gains(scope.lock, saved_gains);
                }
                muted = false;
                saved_gains = {};
            }
        }
    }
    lock.unlock();
}

SoundMuteScope::SoundMuteScope() {
    SoundMute::instance().begin();
}

SoundMuteScope::~SoundMuteScope() {
    SoundMute::instance().end();
}
}
