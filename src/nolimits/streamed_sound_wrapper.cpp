#include "nolimits/streamed_sound_wrapper.hpp"

#include "engine/sound_layer.hpp"
#include "engine/sound_play_handle.hpp"
#include "nolimits/park.hpp"
#include "nolimits/rc_sound.hpp"

#include <algorithm>
#include <memory>

namespace nolimits {
StreamedSoundWrapper::StreamedSoundWrapper(std::shared_ptr<RCSound> const& source) : sound(source) {
    volume = 1.0f;
    gain = sound->volume;
}

void StreamedSoundWrapper::set_volume(float new_volume) {
    mutex.lock();
    if (volume != new_volume) {
        volume = new_volume;
        auto* target = sound.get();
        auto const scaled = gain * new_volume;
        if (target->volume != scaled) {
            target->volume = scaled;
            target->target_gain = scaled;
            target->mark_changed(SoundChange::gain);
        }
        target->fade_rate = 10.0f;
    }
    mutex.unlock();
}

double StreamedSoundWrapper::playback_position() {
    mutex.lock();
    auto position = 0.0;
    if (auto* const handle = sound->play_handle.get(); handle != nullptr) {
        position = engine::SoundLayer::instance()->playback_position(handle);
    }
    mutex.unlock();
    return position;
}

void StreamedSoundWrapper::start_immediately() {
    mutex.lock();
    sound->start_immediately();
    mutex.unlock();
}

void StreamedSoundWrapper::play() {
    mutex.lock();
    auto* target = sound.get();
    if (target->state == SoundState::stopped) {
        target->restart = true;
    }
    target->state = SoundState::fading_in;
    target->fade_rate = 0;
    target->gain = target->volume;
    target->target_gain = target->volume;
    mutex.unlock();
}

void StreamedSoundWrapper::stop_immediately() {
    mutex.lock();
    sound->stop_immediately();
    mutex.unlock();
}

void StreamedSoundWrapper::stop(float fade_time) {
    mutex.lock();
    sound->stop(fade_time);
    mutex.unlock();
}

void StreamedSoundWrapper::set_gain(float new_gain) {
    mutex.lock();
    if (gain != new_gain) {
        gain = new_gain;
        auto* target = sound.get();
        auto const scaled = volume * new_gain;
        if (target->volume != scaled) {
            target->volume = scaled;
            target->target_gain = scaled;
            target->mark_changed(SoundChange::gain);
        }
    }
    mutex.unlock();
}
}
