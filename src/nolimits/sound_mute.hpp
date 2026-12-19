#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/sound_layer.hpp"
#include "engine/spin_lock.hpp"

#include <atomic>
#include <cstdint>

namespace nolimits {
struct SoundMute {
    static SoundMute& instance();

    void begin();
    void end();
    void update();

private:
    engine::SpinLock lock;
    std::int32_t count = 0;
    std::atomic<bool> release_requested = false;
    bool muted = false;
    engine::IntrusivePointer<engine::SoundLayerSyncObject> sync_object;
    engine::MasterGains saved_gains;
};

struct SoundMuteScope {
    SoundMuteScope();
    ~SoundMuteScope();

    SoundMuteScope(SoundMuteScope const&) = delete;
    SoundMuteScope& operator=(SoundMuteScope const&) = delete;
};
}
