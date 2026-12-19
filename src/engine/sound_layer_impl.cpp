#include "engine/sound_layer_impl.hpp"

#include "engine/allege.hpp"
#include "engine/console_front_end.hpp"
#include "engine/csv_helper.hpp"
#include "engine/environment_effects.hpp"
#include "engine/fatal_exception.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/openal_capabilities.hpp"
#include "engine/openal_functions.hpp"
#include "engine/openal/openal.hpp"
#include "engine/openal_library.hpp"
#include "engine/render_view.hpp"
#include "engine/scalar_math.hpp"
#include "engine/semaphore.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/static_sound_buffer_impl.hpp"
#include "engine/system.hpp"
#include "engine/thread.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cinttypes>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <thread>
#include <tuple>
#include <variant>
#include <vector>

namespace engine {
namespace {
constexpr std::uint8_t highest_priority = 4;
constexpr float AUDIBLE_GAIN = 0.015f;
constexpr std::int32_t LOOPBACK_CHANNELS = 2;
constexpr std::int32_t LOOPBACK_RENDER_CHUNK = 0x200;
constexpr float LOWEST_PITCH = 0.1f;
constexpr std::int32_t hrtf_last_status = 5;
enum class HrtfState : std::int32_t {
    unsupported_format = 0,
    disabled = 1,
    denied = 2,
    enabled = 3,
    headphones_detected = 4,
    required = 5,
};

constexpr std::array<HrtfState, 6> HRTF_STATES = {HrtfState::disabled, HrtfState::enabled,             HrtfState::denied,
                                                   HrtfState::required, HrtfState::headphones_detected, HrtfState::unsupported_format};
constexpr std::array<openal::ALfloat, 3> RESTING_SOURCE_VELOCITY = {0.0f, 0.0f, 0.0f};

}

void SoundLayerImpl::set_sources_gain(SoundSource const* sources, std::int32_t count, float const& master_gain, float SoundPlayHandleImpl::* handle_gain) {
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* handle = sources[index].handle;
        if (handle == nullptr) {
            continue;
        }
        OpenAlFunctions::instance().al_source_f(sources[index].name, openal::AL_GAIN, master_gain * (handle->*handle_gain));
        OpenAlFunctions::instance().check_al_error("alSourcef");
    }
}

void SoundPlayHandleImpl::attach_source(SoundSource* new_source, Matrix4x3rm<float> const* listener_inverse) {
    source = new_source;
    new_source->idle_age = 0;
    ASSERT(new_source->stereo == stereo);
    ASSERT(new_source->streaming == streaming);
    new_source->handle = this;
    auto const name = new_source->name;
    if (new_source->streaming) {
        next_stream_buffer = 0;
    } else {
        OpenAlFunctions::instance().al_source_i(name, openal::AL_BUFFER, static_cast<openal::ALint>(buffer->name));
        OpenAlFunctions::instance().check_al_error("alSourcei D");
        OpenAlFunctions::instance().al_source_i(name, openal::AL_LOOPING, playback == PlaybackState::looping);
        OpenAlFunctions::instance().check_al_error("alSourcei E");
        OpenAlFunctions::instance().al_source_i(name, openal::AL_SAMPLE_OFFSET, sample_offset);
        OpenAlFunctions::instance().check_al_error("alSourcei F");
    }
    OpenAlFunctions::instance().al_source_f(name, openal::AL_PITCH, pitch);
    OpenAlFunctions::instance().check_al_error("alSourcef");
    OpenAlFunctions::instance().al_source_f(name, openal::AL_REFERENCE_DISTANCE, reference_distance);
    OpenAlFunctions::instance().check_al_error("alSourcef");
    OpenAlFunctions::instance().al_source_f(name, openal::AL_ROLLOFF_FACTOR, rolloff_factor);
    OpenAlFunctions::instance().check_al_error("alSourcef");
    OpenAlFunctions::instance().al_source_fv(name, openal::AL_VELOCITY, RESTING_SOURCE_VELOCITY.data());
    OpenAlFunctions::instance().check_al_error("alSourcefv");
    auto const& mix = new_source->environment_mix;
    if (mix.x != environment_mix.x || mix.y != environment_mix.y || mix.z != environment_mix.z) {
        new_source->environment_mix = environment_mix;
        if (auto* effects = layer->environment_effects.get()) {
            effects->apply_to_source(new_source->name, environment_mix.x, environment_mix.y, environment_mix.z);
        }
    }
    Vector3<float> source_position;
    if (!relative && !streaming && !stereo) {
        transform_point_matrix4x3rm_dispatched(*listener_inverse, position, source_position);
    }
    OpenAlFunctions::instance().al_source_fv(name, openal::AL_POSITION, &source_position.x);
    OpenAlFunctions::instance().check_al_error("alSourcefv");
    auto const master_gain = !music ? layer->effects_gain : layer->music_gain;
    auto applied_gain = gain;
    if (stereo) {
        if (!relative) {
            applied_gain = distance_attenuated(layer->listener_position, gain);
        }
        attenuated_gain = applied_gain;
    }
    OpenAlFunctions::instance().al_source_f(name, openal::AL_GAIN, master_gain * applied_gain);
    OpenAlFunctions::instance().check_al_error("alSourcef");
    if (streaming) {
        return;
    }
    OpenAlFunctions::instance().al_source_play(name);
    OpenAlFunctions::instance().check_al_error("alSourcePlay");
}

bool SoundLayerImpl::is_playing(SoundPlayHandle const* play_handle) const {
    auto const* const handle = static_cast<SoundPlayHandleImpl const*>(play_handle);
    if (handle->pending_commands.load(std::memory_order_acquire) == 0) {
        return handle->playback != PlaybackState::stopped;
    }
    return handle->starting;
}

float SoundLayerImpl::compute_attenuated_gain(SoundPlayHandleImpl const& handle) const {
    return handle.distance_attenuated(listener_position, handle.gain);
}

void SoundLayerImpl::set_source_gain(SoundPlayHandleImpl* handle, float new_gain) const {
    auto const gain = unit_clamped(new_gain);
    handle->gain = gain;
    auto const* source = handle->source;
    if (source == nullptr) {
        return;
    }
    auto const master_gain = !handle->music ? effects_gain : music_gain;
    if (!handle->stereo) {
        OpenAlFunctions::instance().al_source_f(source->name, openal::AL_GAIN, gain * master_gain);
        OpenAlFunctions::instance().check_al_error("alSourcef");
        return;
    }
    auto attenuated = gain;
    if (!handle->relative) {
        attenuated = handle->distance_attenuated(listener_position, gain);
    }
    handle->attenuated_gain = attenuated;
    OpenAlFunctions::instance().al_source_f(source->name, openal::AL_GAIN, master_gain * attenuated);
    OpenAlFunctions::instance().check_al_error("alSourcef");
}

void SoundLayerImpl::set_source_music(SoundPlayHandleImpl* handle, bool new_music) const {
    handle->music = new_music;
    auto const* source = handle->source;
    if (source == nullptr) {
        return;
    }
    auto const master_gain = new_music ? music_gain : effects_gain;
    if (!handle->stereo) {
        OpenAlFunctions::instance().al_source_f(source->name, openal::AL_GAIN, master_gain * handle->gain);
        OpenAlFunctions::instance().check_al_error("alSourcef");
        return;
    }
    auto attenuated = handle->gain;
    if (!handle->relative) {
        attenuated = handle->distance_attenuated(listener_position, handle->gain);
    }
    handle->attenuated_gain = attenuated;
    OpenAlFunctions::instance().al_source_f(source->name, openal::AL_GAIN, master_gain * attenuated);
    OpenAlFunctions::instance().check_al_error("alSourcef");
}

void SoundLayerImpl::apply_master_gains(float new_effects_gain, float new_music_gain) {
    effects_gain = unit_clamped(new_effects_gain);
    music_gain = unit_clamped(new_music_gain);
    if (!enabled) {
        return;
    }
    set_sources_gain(mono_sources.data(), mono_source_count, effects_gain, &SoundPlayHandleImpl::gain);
    set_sources_gain(stereo_sources.data(), stereo_source_count, effects_gain, &SoundPlayHandleImpl::attenuated_gain);
    set_sources_gain(stream_sources.data(), stream_source_count, music_gain, &SoundPlayHandleImpl::attenuated_gain);
}

SoundPlayHandleImpl* SoundLayerImpl::find_replaceable_handle(bool streaming, bool stereo, SoundPlayHandleImpl const* excluded, std::uint8_t priority,
                                                             float gain_threshold) const {
    SoundPlayHandleImpl* best = nullptr;
    auto best_priority = highest_priority;
    auto best_gain = std::numeric_limits<float>::max();
    for (auto* const handle : handles) {
        if (handle == excluded || handle->streaming != streaming || handle->stereo != stereo ||
            handle->source == nullptr) {
            continue;
        }
        if (best != nullptr && handle->priority >= best_priority) {
            if (handle->priority != best_priority) {
                continue;
            }
            auto const gain = handle->relative ? handle->gain : compute_attenuated_gain(*handle);
            handle->attenuated_gain = gain;
            if (gain < best_gain) {
                best_gain = gain;
                best = handle;
            }
            continue;
        }
        best_gain = handle->relative ? handle->gain : compute_attenuated_gain(*handle);
        handle->attenuated_gain = best_gain;
        best_priority = handle->priority;
        best = handle;
    }
    if (best_gain < gain_threshold && best_priority <= priority) {
        return best;
    }
    return nullptr;
}

void SoundLayerImpl::stop_handle(SoundPlayHandleImpl* handle) {
    handle->playback = PlaybackState::stopped;
    handle->sample_offset = 0;
    openal::ALuint name = 0;
    if (auto* current = handle->source) {
        name = current->name;
        current->handle = nullptr;
        handle->source = nullptr;
        OpenAlFunctions::instance().al_source_stop(name);
        OpenAlFunctions::instance().check_al_error("alSourceStop");
    }
    if (handle->streaming && handle->stream->is_playing()) {
        handle->stream->stop();
    }
    if (name != 0) {
        if (handle->streaming) {
            openal::ALint queued = 0;
            OpenAlFunctions::instance().al_get_source_i(name, openal::AL_BUFFERS_QUEUED, &queued);
            OpenAlFunctions::instance().check_al_error("alGetSourcei");
            while (queued-- != 0) {
                openal::ALuint unqueued = 0;
                OpenAlFunctions::instance().al_source_unqueue_buffers(name, 1, &unqueued);
                OpenAlFunctions::instance().check_al_error("alSourceUnqueueBuffers");
            }
        } else {
            OpenAlFunctions::instance().al_source_i(name, openal::AL_BUFFER, 0);
            OpenAlFunctions::instance().check_al_error("alSourcei C");
        }
    }
    remove_playing_handle(handle);
}

void SoundLayerImpl::remove_playing_handle(SoundPlayHandleImpl* handle) {
    auto const entry = std::find(handles.begin(), handles.end(), handle);
    if (entry == handles.end()) {
        return;
    }
    handles.erase(entry);
}

void SoundLayerImpl::push_command(SoundLayer*& lock, SoundPlayHandleImpl* handle, SoundCommand::Action const& action) {
    if (lock == nullptr) {
        lock = this;
        command_lock.lock();
    }
    commands.emplace_back(handle, action);
}

void SoundLayerImpl::set_environment_preset(SoundLayer*& lock, EnvironmentPreset preset) {
    push_command(lock, nullptr, SoundCommand::SetEnvironmentPreset{.preset = preset});
}

void SoundLayerImpl::process_pending_commands() {
    mutex.lock();
    flush_commands();
    mutex.unlock();
}

void SoundLayerImpl::sync(SoundLayer*& lock, SoundLayerSyncObject* sync_object) {
    push_command(lock, nullptr, SoundCommand::Sync{.sync_object = IntrusivePointer<SoundLayerSyncObject>::retained(sync_object)});
}

void SoundLayerImpl::set_master_gains(SoundLayer*& lock, MasterGains const& gains) {
    push_command(lock, nullptr, SoundCommand::SetMasterGains{.gains = gains});
    requested_gains = gains;
}

MasterGains SoundLayerImpl::master_gains(SoundLayer*& lock) {
    if (lock == nullptr) {
        lock = this;
        command_lock.lock();
    }
    return requested_gains;
}

void SoundLayerImpl::set_listener(SoundLayer*& lock, Matrix4x3rm<float> const& orientation, Vector3<float> const& position,
                                  Vector3<float> const& velocity) {
    push_command(lock, nullptr,
                 SoundCommand::SetListener{
                     .orientation = orientation,
                     .position = position,
                     .velocity = velocity,
                 });
}

void SoundLayerImpl::set_switch(SoundLayer*& lock, SoundLayerSwitch which, bool enabled) {
    switch (which) {
    case SoundLayerSwitch::paused:
        push_command(lock, nullptr, SoundCommand::SetPaused{.paused = enabled});
        break;
    case SoundLayerSwitch::throttled:
        push_command(lock, nullptr, SoundCommand::SetThrottled{.throttled = enabled});
        break;
    case SoundLayerSwitch::environment_effects:
        push_command(lock, nullptr, SoundCommand::SetEnvironmentEffects{.enabled = enabled});
        break;
    default:
        return;
    }
}

void SoundLayerImpl::set_priority(SoundLayer*& lock, SoundPlayHandle* handle, std::uint8_t priority) {
    push_command(lock, static_cast<SoundPlayHandleImpl*>(handle), SoundCommand::SetPriority{.priority = priority});
}

void SoundLayerImpl::play(SoundLayer*& lock, SoundPlayHandle* play_handle, bool looping) {
    auto* const handle = static_cast<SoundPlayHandleImpl*>(play_handle);
    handle->pending_commands.fetch_add(1, std::memory_order_acq_rel);
    handle->starting = true;
    push_command(lock, handle, SoundCommand::Play{.looping = looping});
}

void SoundLayerImpl::stop(SoundLayer*& lock, SoundPlayHandle* play_handle) {
    auto* const handle = static_cast<SoundPlayHandleImpl*>(play_handle);
    handle->pending_commands.fetch_add(1, std::memory_order_acq_rel);
    handle->starting = false;
    push_command(lock, handle, SoundCommand::Stop{});
}

void SoundLayerImpl::set_position(SoundLayer*& lock, SoundPlayHandle* handle, Vector3<float> const& position) {
    push_command(lock, static_cast<SoundPlayHandleImpl*>(handle), SoundCommand::SetPosition{.position = position});
}

void SoundLayerImpl::set_start_position_locked(SoundLayer*& lock, SoundPlayHandle* handle, bool locked) {
    push_command(lock, static_cast<SoundPlayHandleImpl*>(handle), SoundCommand::SetStartPositionLocked{.locked = locked});
}

void SoundLayerImpl::set_relative(SoundLayer*& lock, SoundPlayHandle* handle, bool relative) {
    push_command(lock, static_cast<SoundPlayHandleImpl*>(handle), SoundCommand::SetRelative{.relative = relative});
}

void SoundLayerImpl::set_stationary(SoundLayer*& lock, SoundPlayHandle* handle, bool stationary) {
    push_command(lock, static_cast<SoundPlayHandleImpl*>(handle), SoundCommand::SetStationary{.stationary = stationary});
}

void SoundLayerImpl::set_velocity(SoundLayer*& lock, SoundPlayHandle* handle, Vector3<float> const& velocity) {
    push_command(lock, static_cast<SoundPlayHandleImpl*>(handle), SoundCommand::SetVelocity{.velocity = velocity});
}

void SoundLayerImpl::set_gain(SoundLayer*& lock, SoundPlayHandle* handle, float gain) {
    push_command(lock, static_cast<SoundPlayHandleImpl*>(handle), SoundCommand::SetGain{.gain = gain});
}

void SoundLayerImpl::set_pitch(SoundLayer*& lock, SoundPlayHandle* handle, float pitch) {
    push_command(lock, static_cast<SoundPlayHandleImpl*>(handle), SoundCommand::SetPitch{.pitch = pitch});
}

void SoundLayerImpl::set_music(SoundLayer*& lock, SoundPlayHandle* handle, bool music) {
    push_command(lock, static_cast<SoundPlayHandleImpl*>(handle), SoundCommand::SetMusic{.music = music});
}

void SoundLayerImpl::set_environment_mix(SoundLayer*& lock, SoundPlayHandle* handle, float direct, float first_send, float second_send) {
    push_command(lock, static_cast<SoundPlayHandleImpl*>(handle),
                 SoundCommand::SetEnvironmentMix{.mix = {.x = direct, .y = first_send, .z = second_send}});
}

void SoundLayerImpl::set_distance_attenuation(SoundLayer*& lock, SoundPlayHandle* handle, float reference_distance, float rolloff_factor) {
    push_command(lock, static_cast<SoundPlayHandleImpl*>(handle),
                 SoundCommand::SetDistanceAttenuation{
                     .reference_distance = reference_distance,
                     .rolloff_factor = rolloff_factor,
                 });
}

void SoundLayerImpl::set_hrtf(SoundLayer*& lock, HrtfMode mode) {
    push_command(lock, nullptr, SoundCommand::SetHrtf{.mode = mode});
}

SoundLayerImpl::SoundLayerImpl() {
    auto const clear_sources = [](auto& sources) {
        for (auto& source : sources) {
            source.handle = nullptr;
            source.name = 0;
            source.idle_age = 0;
            source.stereo = false;
            source.streaming = false;
            source.environment_mix = {};
        }
    };
    device = nullptr;
    context = nullptr;
    clear_sources(mono_sources);
    clear_sources(stereo_sources);
    clear_sources(stream_sources);
    mono_source_count = 0;
    stereo_source_count = 0;
    stream_source_count = 0;
    last_update_milliseconds = 0;
    loopback_samples = 0;
    enabled = false;
    opened = false;
    running = false;
    device_open = false;
    device_flags = {};
    saved_device_flags = {};
    thread = std::make_unique<Thread>(std::bind(&SoundLayerImpl::run, this));
    listener_orientation = Matrix4x3rm<float>::identity();
    listener_position = {};
    listener_velocity = {};
    environment_preset = EnvironmentPreset::none;
    environment_changes = {};
    effects_gain = 1.0f;
    music_gain = 1.0f;
    loopback = false;
    paused = false;
    throttled = false;
    device_paused = false;
    static_buffer_data = false;
    if (!std::atomic_ref{running}.exchange(true, std::memory_order_acq_rel)) {
        thread->start();
    }
}

bool SoundLayerImpl::is_opened() const {
    return std::atomic_ref{opened}.load(std::memory_order_acquire);
}

std::string const& SoundLayerImpl::name() const {
    return device_name;
}

double SoundLayerImpl::playback_position(SoundPlayHandle const* play_handle) const {
    auto const* const handle = static_cast<SoundPlayHandleImpl const*>(play_handle);
    if (!handle->streaming) {
        return -1;
    }
    if (!is_playing(handle)) {
        return -1;
    }
    auto* const stream = handle->stream.get();
    if (stream == nullptr) {
        return -1;
    }
    return stream->position_seconds();
}

std::uint64_t SoundLayerImpl::static_sound_memory() const {
    return std::atomic_ref{static_sound_memory_bytes}.load(std::memory_order_acquire);
}

void SoundLayerImpl::unlock() {
    command_lock.unlock();
}

void SoundLayerImpl::process_commands() {
    struct CommandExecutor {
        SoundLayerImpl* layer;
        SoundPlayHandleImpl* handle;

        void operator()(SoundCommand::SetEnvironmentEffects const& command) const {
            layer->enable_environment_effects(command.enabled);
        }

        void operator()(SoundCommand::SetEnvironmentPreset const& command) const {
            if (layer->environment_preset != command.preset) {
                layer->environment_preset = command.preset;
                layer->environment_changes |= EnvironmentChange::preset;
            }
        }

        void operator()(SoundCommand::SetListener const& command) const {
            layer->listener_orientation = command.orientation;
            layer->listener_position = command.position;
            layer->listener_velocity = command.velocity;
        }

        void operator()(SoundCommand::SetPaused const& command) const {
            layer->pause_all(command.paused);
        }

        void operator()(SoundCommand::SetMasterGains const& command) const {
            layer->apply_master_gains(command.gains.effects, command.gains.music);
        }

        void operator()(SoundCommand::SetPosition const& command) const {
            handle->position = command.position;
            if (!handle->start_position_locked || handle->playback == PlaybackState::stopped) {
                handle->start_position = command.position;
            }
        }

        void operator()(SoundCommand::SetPriority const& command) const {
            handle->priority = command.priority;
        }

        void operator()(SoundCommand::Play const& command) const {
            layer->start_playing(handle, command.looping);
            handle->pending_commands.fetch_sub(1, std::memory_order_acq_rel);
        }

        void operator()(SoundCommand::Stop const&) const {
            layer->stop_handle(handle);
            handle->pending_commands.fetch_sub(1, std::memory_order_acq_rel);
        }

        void operator()(SoundCommand::SetMusic const& command) const {
            layer->set_source_music(handle, command.music);
        }

        void operator()(SoundCommand::SetEnvironmentMix const& command) const {
            handle->environment_mix = command.mix;
            if (handle->source != nullptr) {
                layer->environment_changes |= EnvironmentChange::mix;
            }
        }

        void operator()(SoundCommand::SetGain const& command) const {
            layer->set_source_gain(handle, command.gain);
        }

        void operator()(SoundCommand::SetPitch const& command) const {
            layer->apply_pitch(handle, command.pitch);
        }

        void operator()(SoundCommand::SetDistanceAttenuation const& command) const {
            layer->apply_distance_attenuation(handle, command);
        }

        void operator()(SoundCommand::SetStartPositionLocked const& command) const {
            handle->start_position_locked = command.locked;
        }

        void operator()(SoundCommand::SetRelative const& command) const {
            handle->relative = command.relative;
        }

        void operator()(SoundCommand::SetStationary const& command) const {
            handle->stationary = command.stationary;
        }

        void operator()(SoundCommand::SetVelocity const& command) const {
            handle->velocity = command.velocity;
        }

        void operator()(SoundCommand::SetThrottled const& command) const {
            layer->throttled = command.throttled;
        }

        void operator()(SoundCommand::SetDevicePaused const& command) const {
            if (layer->device_paused == command.paused) {
                return;
            }
            layer->device_paused = command.paused;
            if (!command.paused) {
                OpenAlFunctions::instance().alc_process_context(layer->context);
            } else {
                OpenAlFunctions::instance().alc_suspend_context(layer->context);
            }
        }

        void operator()(SoundCommand::SetHrtf const& command) const {
            layer->apply_hrtf(command.mode);
        }

        void operator()(SoundCommand::Sync const& command) const {
            if (command.sync_object != nullptr) {
                command.sync_object->synced.store(true, std::memory_order_release);
            }
        }
    };

    for (auto const& command : processing_commands) {
        std::visit(CommandExecutor{.layer = this, .handle = command.handle.get()}, command.action);
    }
    processing_commands.clear();
}

void SoundLayerImpl::pause_all(bool pause) {
    if (paused == pause) {
        return;
    }
    paused = pause;
    for (auto* handle : registered_handles) {
        if (handle == nullptr) {
            continue;
        }
        if (handle->stream != nullptr) {
            handle->stream->set_paused(pause);
        }
        auto const* source = handle->source;
        if (source == nullptr || source->name == 0) {
            continue;
        }
        if (pause != 0) {
            OpenAlFunctions::instance().al_source_pause(source->name);
        } else {
            OpenAlFunctions::instance().al_source_play(source->name);
        }
    }
}

void SoundLayerImpl::apply_pitch(SoundPlayHandleImpl* handle, float value) {
    auto const clamped = value > LOWEST_PITCH ? std::fmin(value, 10.0f) : LOWEST_PITCH;
    if (clamped == handle->pitch) {
        return;
    }
    handle->pitch = clamped;
    if (auto const* source = handle->source) {
        OpenAlFunctions::instance().al_source_f(source->name, openal::AL_PITCH, clamped);
        OpenAlFunctions::instance().check_al_error("alSourcef");
    }
}

void SoundLayerImpl::apply_distance_attenuation(SoundPlayHandleImpl* handle, SoundCommand::SetDistanceAttenuation const& attenuation) {
    auto const reference = std::max(attenuation.reference_distance, 0.0f);
    auto const rolloff = std::max(attenuation.rolloff_factor, 0.0f);
    handle->reference_distance = reference;
    handle->rolloff_factor = rolloff;
    if (handle->source == nullptr) {
        return;
    }
    OpenAlFunctions::instance().al_source_f(handle->source->name, openal::AL_REFERENCE_DISTANCE, reference);
    OpenAlFunctions::instance().check_al_error("alSourcef");
    OpenAlFunctions::instance().al_source_f(handle->source->name, openal::AL_ROLLOFF_FACTOR, rolloff);
    OpenAlFunctions::instance().check_al_error("alSourcef");
    OpenAlFunctions::instance().al_source_f(handle->source->name, openal::AL_MAX_DISTANCE, handle->maximum_distance);
    OpenAlFunctions::instance().check_al_error("alSourcef");
}

void SoundLayerImpl::start_playing(SoundPlayHandleImpl* handle, bool looping) {
    if (handle->playback != PlaybackState::stopped) {
        return;
    }
    handle->sample_offset = 0;
    if (handle->streaming && !handle->stream->start()) {
        return;
    }
    handle->playback = looping ? PlaybackState::looping : PlaybackState::once;
    handle->sample_offset = 0;
    if (std::find(handles.begin(), handles.end(), handle) == handles.end()) {
        handle->start_position = handle->position;
        handle->attenuated_gain = handle->relative ? handle->gain : handle->distance_attenuated(listener_position, handle->gain);
        handles.push_back(handle);
    }
    if (handle->streaming) {
        if (handle->stream_buffers[0] == 0 || handle->stream_buffers[1] == 0) {
            return;
        }
    } else if (handle->buffer == nullptr || handle->buffer->name == 0) {
        return;
    }
    if (!enabled || !(handle->attenuated_gain > AUDIBLE_GAIN)) {
        return;
    }
    auto* const source = acquire_source(handle);
    if (source == nullptr) {
        return;
    }
    handle->attach_source(source, &listener_orientation);
}

SoundSource* SoundLayerImpl::acquire_source(SoundPlayHandleImpl* handle) {
    auto const stereo = handle->stereo;
    auto const streaming = handle->streaming;
    ASSERT(!streaming || stereo);
    if (mono_source_count < 1 || stereo_source_count < 1 || stream_source_count < 1) {
        log_at_level(LogLevel::warning)("SoundLayer: no overwrite found\n");
        return nullptr;
    }
    if (auto* const current = handle->source) {
        handle->source = nullptr;
        auto const name = current->name;
        OpenAlFunctions::instance().al_source_stop(name);
        OpenAlFunctions::instance().check_al_error("alSourceStop");
        current->handle = nullptr;
        if (!streaming) {
            OpenAlFunctions::instance().al_source_i(name, openal::AL_BUFFER, 0);
            OpenAlFunctions::instance().check_al_error("alSourcei A");
            return current;
        }
        openal::ALint queued = 0;
        OpenAlFunctions::instance().al_get_source_i(name, openal::AL_BUFFERS_QUEUED, &queued);
        OpenAlFunctions::instance().check_al_error("alGetSourcei");
        while (queued-- != 0) {
            openal::ALuint unqueued = 0;
            OpenAlFunctions::instance().al_source_unqueue_buffers(name, 1, &unqueued);
            OpenAlFunctions::instance().check_al_error("alSourceUnqueueBuffers");
        }
        return current;
    }
    SoundSource* found = nullptr;
    if (streaming) {
        for (std::int32_t index = 0; index < stream_source_count; ++index) {
            if (stream_sources[index].handle == nullptr) {
                return &stream_sources[index];
            }
        }
    } else if (stereo) {
        found = longest_idle_source(stereo_sources.data(), stereo_source_count);
    } else {
        found = longest_idle_source(mono_sources.data(), mono_source_count);
    }
    if (found != nullptr) {
        return found;
    }
    auto* const replaced =
        find_replaceable_handle(streaming, stereo, handle, highest_priority, std::numeric_limits<float>::max());
    if (replaced == nullptr) {
        log_at_level(LogLevel::warning)("SoundLayer: no overwrite found\n");
        return nullptr;
    }
    auto* const source = replaced->source;
    replaced->release_source();
    return source;
}

SoundSource* SoundLayerImpl::longest_idle_source(SoundSource* sources, std::int32_t count) {
    SoundSource* found = nullptr;
    std::int32_t longest = 0;
    for (std::int32_t index = 0; index < count; ++index) {
        auto& source = sources[index];
        if (source.handle != nullptr) {
            continue;
        }
        if (found == nullptr || source.idle_age > longest) {
            longest = source.idle_age;
            found = &source;
        }
    }
    return found;
}

void SoundLayerImpl::refill_stream(SoundPlayHandleImpl* handle, float time_step) {
    auto* const stream = handle->stream.get();
    auto const has_buffers = handle->streaming ? handle->stream_buffers[0] != 0 && handle->stream_buffers[1] != 0
                                                    : handle->buffer != nullptr && handle->buffer->name != 0;
    if (!has_buffers || handle->source == nullptr) {
        skip_stream(handle, time_step);
        return;
    }
    auto const name = handle->source->name;
    openal::ALint queued = 0;
    OpenAlFunctions::instance().al_get_source_i(name, openal::AL_BUFFERS_QUEUED, &queued);
    OpenAlFunctions::instance().check_al_error("alGetSourcei");
    std::int32_t free_buffers = 2;
    if (queued >= 1) {
        openal::ALint processed = 0;
        OpenAlFunctions::instance().al_get_source_i(name, openal::AL_BUFFERS_PROCESSED, &processed);
        OpenAlFunctions::instance().check_al_error("alGetSourcei");
        for (std::int32_t index = 0; index < processed; ++index) {
            openal::ALuint unqueued = 0;
            OpenAlFunctions::instance().al_source_unqueue_buffers(name, 1, &unqueued);
            OpenAlFunctions::instance().check_al_error("alSourceUnqueueBuffers");
        }
        free_buffers = processed - queued + 2;
        if (free_buffers < 1) {
            return;
        }
    }
    std::int32_t filled = 0;
    for (std::int32_t index = 0; index < free_buffers; ++index) {
        auto buffer = handle->stream_buffers.data()[handle->next_stream_buffer];
        filled = fill_stream_buffer(stream, handle->playback == PlaybackState::looping, buffer);
        if (filled < 1) {
            break;
        }
        handle->next_stream_buffer ^= 1;
        handle->sample_offset += filled;
        OpenAlFunctions::instance().al_source_queue_buffers(name, 1, &buffer);
        OpenAlFunctions::instance().check_al_error("alSourceQueueBuffers");
    }
    if (filled < 1) {
        handle->release_source();
        handle->playback = PlaybackState::stopped;
        remove_playing_handle(handle);
        return;
    }
    openal::ALint state = openal::AL_INITIAL;
    OpenAlFunctions::instance().al_get_source_i(name, openal::AL_SOURCE_STATE, &state);
    if (state == openal::AL_PLAYING) {
        return;
    }
    OpenAlFunctions::instance().al_source_play(name);
    OpenAlFunctions::instance().check_al_error("alSourcePlay");
}

void SoundLayerImpl::skip_stream(SoundPlayHandleImpl* handle, float time_step) {
    auto* const stream = handle->stream.get();
    if (stream->has_audio()) {
        auto const skipped = static_cast<std::int32_t>(handle->pitch * time_step * static_cast<float>(handle->frequency));
        if (skipped >= 1) {
            handle->sample_offset += skipped;
            stream->read_audio(skipped, nullptr);
        }
    }
    if (!stream->is_finished()) {
        return;
    }
    auto const playback = handle->playback;
    stream->stop();
    if (playback == PlaybackState::looping) {
        stream->start();
        handle->sample_offset = 0;
        return;
    }
    handle->playback = PlaybackState::stopped;
    remove_playing_handle(handle);
}

std::int32_t SoundLayerImpl::upload_stream_buffer(openal::ALuint buffer, StreamBufferFormat const& format, std::uint8_t const* decoded,
                                                  std::uint8_t* converted, std::int32_t filled) {
    auto const frequency = static_cast<openal::ALsizei>(format.frequency);
    if (format.stereo) {
        OpenAlFunctions::instance().al_buffer_data(buffer, format.al_format, decoded, filled, frequency);
        OpenAlFunctions::instance().check_al_error("alBufferData");
        return format.eight_bit ? filled / 2 : filled / 4;
    }
    if (format.eight_bit) {
        for (std::int32_t index = 0; index < filled; ++index) {
            converted[2 * index] = decoded[index];
            converted[2 * index + 1] = decoded[index];
        }
        OpenAlFunctions::instance().al_buffer_data(buffer, format.al_format, converted, filled << 1, frequency);
        OpenAlFunctions::instance().check_al_error("alBufferData");
        return filled;
    }
    auto const frames = filled >> 1;
    for (std::int32_t index = 0; index < frames; ++index) {
        std::memcpy(converted + 4 * index, decoded + 2 * index, 2);
        std::memcpy(converted + 4 * index + 2, decoded + 2 * index, 2);
    }
    OpenAlFunctions::instance().al_buffer_data(buffer, format.al_format, converted, frames * 4, frequency);
    OpenAlFunctions::instance().check_al_error("alBufferData");
    return frames;
}

std::int32_t SoundLayerImpl::fill_stream_buffer(AVStream* stream, bool looping, openal::ALuint buffer) {
    std::array<std::uint8_t, 0x8000> decoded;
    std::array<std::uint8_t, 0x10000> converted;
    if (!stream->is_playing()) {
        return 0;
    }
    if (stream->has_error() || (!looping && stream->is_finished())) {
        stream->stop();
        return 0;
    }
    std::uint32_t const buffer_bytes = !stream->low_latency ? 0x8000 : 0x1000;
    auto const audio_format = stream->audio_format();
    StreamBufferFormat const format = {
        .frequency = audio_format.frequency,
        .stereo = audio_format.channels == 2,
        .eight_bit = audio_format.bits == 8,
        .al_format = audio_format.bits == 8 ? openal::AL_FORMAT_STEREO8 : openal::AL_FORMAT_STEREO16,
    };
    auto const stereo_bytes = buffer_bytes >> (format.stereo ? 0 : 1);
    auto const half_bytes = stereo_bytes >> 1;
    auto const wanted = static_cast<std::int32_t>(format.eight_bit ? half_bytes : stereo_bytes);
    auto const frame_shift = (format.stereo ? 1 : 0) + (format.eight_bit ? 0 : 1);
    auto samples = stream->read_audio(static_cast<std::int32_t>(static_cast<std::uint32_t>(wanted) >> frame_shift), decoded.data());
    if (stream->has_error() || samples < 0) {
        return 0;
    }
    std::int32_t filled = 0;
    auto padded = false;
    if (looping) {
        while (true) {
            filled = (samples << frame_shift) + filled;
            auto const remaining = wanted - filled;
            if (remaining <= 0) {
                break;
            }
            if (!stream->is_finished()) {
                padded = stream->is_audio_finished();
                break;
            }
            stream->stop();
            stream->start();
            samples = stream->read_audio(remaining >> frame_shift, decoded.data() + filled);
            if (stream->has_error() || samples < 0) {
                return 0;
            }
        }
    } else {
        filled = samples << frame_shift;
        padded = wanted > filled && stream->is_audio_finished();
    }
    if (padded) {
        auto const missing = static_cast<std::size_t>(wanted - filled);
        if (format.eight_bit) {
            std::memset(decoded.data() + filled, 0x80, missing);
            filled = static_cast<std::int32_t>(half_bytes);
        } else {
            std::memset(decoded.data() + filled, 0, missing);
            filled = static_cast<std::int32_t>(stereo_bytes);
        }
    } else if (filled == 0) {
        return 0;
    }
    return upload_stream_buffer(buffer, format, decoded.data(), converted.data(), filled);
}

void SoundLayerImpl::update_streams(std::vector<SoundPlayHandleImpl*>& streaming, float time_step) {
    streaming.clear();
    for (auto* handle : handles) {
        if (handle->streaming && handle->playback != PlaybackState::stopped && !paused) {
            streaming.push_back(handle);
        }
    }
    if (streaming.empty()) {
        return;
    }
    auto const started = System::profiling_clock_nanoseconds();
    while (!streaming.empty()) {
        std::size_t waiting = 0;
        for (auto index = streaming.size(); index != 0; --index) {
            auto* const handle = streaming[index - 1];
            auto const video = handle->stream->has_video();
            waiting += video ? 1 : 0;
            if (video && waiting != streaming.size()) {
                continue;
            }
            refill_stream(handle, time_step);
            streaming.erase(streaming.begin() + static_cast<std::ptrdiff_t>(index - 1));
        }
    }
    add_sound_update_microseconds(System::nanoseconds_to_microseconds(System::profiling_clock_nanoseconds() - started));
}

void SoundLayerImpl::apply_hrtf(HrtfMode mode) {
    if (!enabled) {
        return;
    }
    auto const* mode_text = mode == HrtfMode::on ? "On" : mode == HrtfMode::off ? "Off" : "Auto";
    leveled_log()(LogLevel::verbose, "Request HRTF=%s\n", mode_text);
    if (!OpenAlCapabilities::instance().hrtf) {
        return;
    }
    std::string status;
    openal::ALint value = 0;
    OpenAlFunctions::instance().alc_get_integers(device, openal::ALC_HRTF_STATUS_SOFT, 1, &value);
    auto state = HrtfState::denied;
    auto const* status_text = "Disabled because unknown reason";
    if (static_cast<std::uint32_t>(value) <= hrtf_last_status) {
        state = HRTF_STATES.data()[value];
        status_text = hrtf_status_texts()[value];
    }
    status.assign(status_text);
    leveled_log()(LogLevel::verbose, "  Current HRTF Status: %s.\n", status.c_str());
    auto change_needed = false;
    if (state == HrtfState::disabled || state == HrtfState::denied) {
        change_needed = mode != HrtfMode::off;
    } else if (state == HrtfState::enabled || state == HrtfState::headphones_detected) {
        change_needed = mode != HrtfMode::on;
    }
    if (!change_needed) {
        leveled_log()(LogLevel::verbose, "  No change required or possible.\n");
        return;
    }
    device_flags &= ~(SoundOpenRequestFlag::hrtf_on | SoundOpenRequestFlag::hrtf_off);
    std::vector<openal::ALint> attributes;
    attributes.reserve(3);
    attributes.push_back(openal::ALC_HRTF_SOFT);
    if (mode == HrtfMode::on) {
        leveled_log()(LogLevel::verbose, "  Changing to On...\n");
        attributes.push_back(1);
        device_flags |= SoundOpenRequestFlag::hrtf_on;
    } else if (mode == HrtfMode::off) {
        leveled_log()(LogLevel::verbose, "  Changing to Off...\n");
        attributes.push_back(0);
        device_flags |= SoundOpenRequestFlag::hrtf_off;
    } else {
        leveled_log()(LogLevel::verbose, "  Changing to Auto...\n");
        attributes.push_back(2);
    }
    attributes.push_back(0);
    OpenAlFunctions::instance().alc_reset_device(device, attributes.data());
    status_text = "Disabled because not available";
    if (OpenAlCapabilities::instance().hrtf) {
        openal::ALint new_value = 0;
        OpenAlFunctions::instance().alc_get_integers(device, openal::ALC_HRTF_STATUS_SOFT, 1, &new_value);
        status_text = static_cast<std::uint32_t>(new_value) <= hrtf_last_status ? hrtf_status_texts()[new_value] : "Disabled because unknown reason";
    }
    status.assign(status_text);
    leveled_log()(LogLevel::verbose, "  New HRTF Status: %s.\n", status.c_str());
}

void SoundLayerImpl::device_names(std::vector<std::string>& names) {
    if (!is_opened()) {
        list_devices();
    }
    names.clear();
    for (auto const& device : sound_devices()) {
        if (std::find(names.begin(), names.end(), device.name) == names.end()) {
            names.push_back(device.name);
        }
    }
}

bool SoundLayerImpl::hrtf_status(bool& hrtf_enabled, std::string& status_text) {
    mutex.lock();
    for (auto round = 0; round < 2; ++round) {
        process_commands();
        command_lock.lock();
        commands.swap(processing_commands);
        command_lock.unlock();
    }
    auto const layer_enabled = enabled;
    if (layer_enabled) {
        hrtf_enabled = false;
        auto const* text = "Disabled because unknown reason";
        if (!OpenAlCapabilities::instance().hrtf) {
            text = "Disabled because not available";
        } else {
            openal::ALint value = 0;
            OpenAlFunctions::instance().alc_get_integers(device, openal::ALC_HRTF_STATUS_SOFT, 1, &value);
            switch (value) {
            case openal::ALC_HRTF_DISABLED_SOFT:
                text = "Disabled";
                break;
            case openal::ALC_HRTF_ENABLED_SOFT:
                hrtf_enabled = true;
                text = "Enabled";
                break;
            case openal::ALC_HRTF_REQUIRED_SOFT:
                hrtf_enabled = true;
                text = "Enabled because it is required";
                break;
            case openal::ALC_HRTF_HEADPHONES_DETECTED_SOFT:
                hrtf_enabled = true;
                text = "Enabled because headphones detected";
                break;
            case openal::ALC_HRTF_UNSUPPORTED_FORMAT_SOFT:
                text = "Disabled because unsupported format";
                break;
            default:
                break;
            }
        }
        status_text.assign(text);
    }
    mutex.unlock();
    return layer_enabled;
}

void SoundLayerImpl::run() {
    std::vector<SoundPlayHandleImpl*> streaming;
    while (std::atomic_ref{running}.load(std::memory_order_acquire)) {
        if (fatal_shutdown_started() != 0) {
            wait_for_sound_frame();
        }
        auto const started = System::milliseconds();
        mutex.lock();
        if (device_open) {
            process_commands();
            command_lock.lock();
            commands.swap(processing_commands);
            command_lock.unlock();
            if (!device_paused) {
                update(streaming);
            }
        }
        mutex.unlock();
        std::uint32_t const period = loopback || !throttled ? 10 : 120;
        auto const elapsed = static_cast<std::uint32_t>(System::milliseconds() - started);
        System::sleep(period > elapsed ? period - elapsed : 1);
    }
}

void SoundLayerImpl::update(std::vector<SoundPlayHandleImpl*>& streaming) {
    auto const now = static_cast<std::uint32_t>(System::milliseconds());
    float time_step = 0;
    if (loopback) {
        time_step = static_cast<float>(loopback_samples) / static_cast<float>(offline_frequency);
        loopback_samples = 0;
    } else {
        time_step = static_cast<float>(now - last_update_milliseconds) * 0.001f;
    }
    last_update_milliseconds = now;
    auto const inverse_time_step = !(time_step >= 0x1p-22f) ? 0.0f : 1.0f / time_step;
    OpenAlFunctions::instance().check_al_error(nullptr);
    if (has_flag(environment_changes, EnvironmentChange::preset)) {
        if (environment_effects != nullptr) {
            environment_effects->apply_preset(environment_preset);
        }
        environment_changes &= ~EnvironmentChange::preset;
    }
    if (has_flag(environment_changes, EnvironmentChange::mix)) {
        for (auto entry = handles.rbegin(); entry != handles.rend(); ++entry) {
            auto* const handle = *entry;
            auto* const source = handle->source;
            if (source == nullptr) {
                continue;
            }
            auto const& mix = handle->environment_mix;
            if (source->environment_mix.x == mix.x && source->environment_mix.y == mix.y && source->environment_mix.z == mix.z) {
                continue;
            }
            source->environment_mix = mix;
            if (environment_effects != nullptr) {
                environment_effects->apply_to_source(source->name, mix.x, mix.y, mix.z);
            }
        }
        environment_changes &= ~EnvironmentChange::mix;
    }
    for (auto entry = handles.rbegin(); entry != handles.rend(); ++entry) {
        auto* const handle = *entry;
        handle->attenuated_gain = handle->relative ? handle->gain : handle->distance_attenuated(listener_position, handle->gain);
    }
    update_streams(streaming, time_step);
    release_silent_sources();
    attach_audible_handles(time_step);
    place_sources(inverse_time_step);
    age_idle_sources(mono_sources.data(), mono_source_count);
    age_idle_sources(stereo_sources.data(), stereo_source_count);
    age_idle_sources(stream_sources.data(), stream_source_count);
}

void SoundLayerImpl::remove_playing_handle_at(std::size_t index) {
    handles[index] = handles.back();
    handles.pop_back();
}

void SoundLayerImpl::release_silent_sources() {
    for (auto index = handles.size(); index != 0; --index) {
        auto* const handle = handles[index - 1];
        if (!handle->streaming && handle->playback == PlaybackState::once && handle->source != nullptr) {
            openal::ALint state = 0;
            OpenAlFunctions::instance().al_get_source_i(handle->source->name, openal::AL_SOURCE_STATE, &state);
            OpenAlFunctions::instance().check_al_error("alGetSourcei");
            if (state != openal::AL_PLAYING) {
                handle->playback = PlaybackState::stopped;
                handle->sample_offset = 0;
                OpenAlFunctions::instance().al_source_stop(handle->source->name);
                OpenAlFunctions::instance().check_al_error("alSourceStop");
                OpenAlFunctions::instance().al_source_f(handle->source->name, openal::AL_GAIN, 0);
                OpenAlFunctions::instance().check_al_error("alSourcef");
                OpenAlFunctions::instance().al_source_i(handle->source->name, openal::AL_BUFFER, 0);
                if (OpenAlFunctions::instance().check_al_error("alSourcei B")) {
                    log_at_level(LogLevel::warning)("SourceState=0x%x\n", state);
                }
                handle->source->handle = nullptr;
                handle->source = nullptr;
                remove_playing_handle_at(index - 1);
                continue;
            }
        }
        if (handle->source == nullptr) {
            continue;
        }
        if (handle->gain != 0 && !(handle->attenuated_gain < 0.012f)) {
            continue;
        }
        handle->release_source();
    }
}

void SoundLayerImpl::attach_audible_handles(float time_step) {
    for (auto index = handles.size(); index != 0; --index) {
        auto* const handle = handles[index - 1];
        if (handle->source != nullptr) {
            continue;
        }
        SoundSource* sources = nullptr;
        std::int32_t count = 0;
        if (handle->streaming) {
            if (handle->stream_buffers[0] == 0 || handle->stream_buffers[1] == 0 || !(handle->attenuated_gain > AUDIBLE_GAIN)) {
                continue;
            }
            sources = stream_sources.data();
            count = stream_source_count;
        } else {
            auto* const buffer = handle->buffer.get();
            if (buffer->sample_count != 0) {
                std::uint64_t const offset = static_cast<std::uint32_t>(handle->sample_offset > 0 ? handle->sample_offset : 0);
                auto position = static_cast<std::uint64_t>(time_step * handle->pitch * static_cast<float>(buffer->frequency)) + offset;
                if (position >= buffer->sample_count) {
                    if (handle->playback != PlaybackState::looping) {
                        handle->playback = PlaybackState::stopped;
                        handle->sample_offset = 0;
                        remove_playing_handle_at(index - 1);
                        continue;
                    }
                    position %= buffer->sample_count;
                }
                handle->sample_offset = static_cast<openal::ALint>(position < INT32_MAX ? position : INT32_MAX);
            }
            if (buffer->name == 0 || !(handle->attenuated_gain > AUDIBLE_GAIN)) {
                continue;
            }
            sources = handle->stereo ? stereo_sources.data() : mono_sources.data();
            count = handle->stereo ? stereo_source_count : mono_source_count;
        }
        if (count >= 1) {
            if (auto* const source = longest_idle_source(sources, count)) {
                handle->attach_source(source, &listener_orientation);
                continue;
            }
        }
        auto* const replaced = find_replaceable_handle(handle->streaming, handle->stereo, nullptr, handle->priority,
                                                       handle->attenuated_gain);
        if (replaced == nullptr) {
            continue;
        }
        auto* const source = replaced->source;
        replaced->release_source();
        handle->attach_source(source, &listener_orientation);
    }
}

void SoundLayerImpl::place_sources(float inverse_time_step) {
    for (auto entry = handles.rbegin(); entry != handles.rend(); ++entry) {
        auto* const handle = *entry;
        if (handle->source != nullptr) {
            Vector3<float> position = {};
            Vector3<float> velocity = {};
            if (!handle->relative && !handle->streaming && !handle->stereo) {
                velocity = listener_relative_velocity(*handle, inverse_time_step);
                transform_point_matrix4x3rm_dispatched(listener_orientation, handle->position, position);
            }
            auto const name = handle->source->name;
            OpenAlFunctions::instance().al_source_fv(name, openal::AL_POSITION, &position.x);
            OpenAlFunctions::instance().check_al_error("alSourcefv");
            OpenAlFunctions::instance().al_source_fv(name, openal::AL_VELOCITY, &velocity.x);
            OpenAlFunctions::instance().check_al_error("alSourcefv");
            if (handle->stereo) {
                auto const master_gain = !handle->music ? effects_gain : music_gain;
                OpenAlFunctions::instance().al_source_f(handle->source->name, openal::AL_GAIN, master_gain * handle->attenuated_gain);
                OpenAlFunctions::instance().check_al_error("alSourcef");
            }
        }
        handle->start_position = handle->position;
    }
}

Vector3<float> SoundLayerImpl::listener_relative_velocity(SoundPlayHandleImpl const& handle, float inverse_time_step) const {
    if (!handle.start_position_locked) {
        return {};
    }
    Vector3<float> velocity = {};
    if (!handle.stationary) {
        velocity = handle.velocity;
    } else if (inverse_time_step != 0) {
        velocity = {
            .x = (handle.position.x - handle.start_position.x) * inverse_time_step,
            .y = (handle.position.y - handle.start_position.y) * inverse_time_step,
            .z = inverse_time_step * (handle.position.z - handle.start_position.z),
        };
    }
    Vector3<float> const relative = {
        .x = velocity.x - listener_velocity.x,
        .y = velocity.y - listener_velocity.y,
        .z = velocity.z - listener_velocity.z,
    };
    return listener_orientation.rotate_vector(relative);
}

void SoundLayerImpl::age_idle_sources(SoundSource* sources, std::int32_t count) {
    for (auto index = count; index >= 1; --index) {
        auto& source = sources[index - 1];
        if (source.handle == nullptr && source.idle_age != std::numeric_limits<std::int32_t>::max()) {
            ++source.idle_age;
        }
    }
}

void SoundLayerImpl::enable_environment_effects(bool effects_enabled) {
    if (!enabled) {
        return;
    }
    if ((environment_effects != nullptr) == effects_enabled) {
        return;
    }
    if (!effects_enabled) {
        environment_effects.reset();
        return;
    }
    std::vector<openal::ALuint> sources;
    for (std::int32_t index = 0; index < mono_source_count; ++index) {
        sources.push_back(mono_sources[index].name);
    }
    for (std::int32_t index = 0; index < stereo_source_count; ++index) {
        sources.push_back(stereo_sources[index].name);
    }
    for (std::int32_t index = 0; index < stream_source_count; ++index) {
        sources.push_back(stream_sources[index].name);
    }
    environment_effects = std::make_unique<EnvironmentEffects>(sources);
}

bool SoundLayerImpl::open(std::string const& requested_device, std::string const& options, SoundOpenRequestFlag const* flags) {
    mutex.lock();
    if (!enabled) {
        log_at_level(LogLevel::detail)("SoundLayer::open(\"%s\", %d)...\n", requested_device.c_str(), static_cast<std::uint32_t>(*flags));
        list_devices();
        environment_preset = EnvironmentPreset::none;
        environment_changes = {};
        device_flags = *flags;
        device_options = options;
        auto const copied_flags = *flags;
        open_device(requested_device, options, &copied_flags, 0);
        log_at_level(LogLevel::detail)("...SoundLayer::open: %d\n", static_cast<std::uint32_t>(enabled));
    }
    mutex.unlock();
    return is_opened();
}

void SoundLayerImpl::list_devices() {
    mutex.lock();
    auto& devices = sound_devices();
    if (!enabled && devices.empty()) {
        if (!openal_library_loaded()) {
            FilePath library_path;
            leveled_log()(LogLevel::detail, "%s", "Preflight OpenAL\n");
            release_openal_library();
            leveled_log()(LogLevel::detail, "%s", "System Library...\n");
            library_path.clear();
            if (load_openal_library(library_path, 0, 0)) {
                auto const& functions = OpenAlFunctions::instance();
                std::array<std::int32_t, 4> version{};
                functions.alc_get_integers(nullptr, openal::ALC_MAJOR_VERSION, 4, version.data());
                auto const major = version[0];
                version = {};
                functions.alc_get_integers(nullptr, openal::ALC_MINOR_VERSION, 4, version.data());
                auto const minor = version[0];
                log_detail("OpenAL version: %d.%d\n", major, minor);
                if (major < 1 || (major == 1 && minor <= 0)) {
                    leveled_log()(LogLevel::detail, "%s", "1.1 or newer is required, unloading...\n");
                    release_openal_library();
                }
            }
            if (openal_library_loaded()) {
                std::vector<std::string> names;
                auto can_enumerate_all = false;
                if (OpenAlFunctions::instance().list_device_names(names, false, can_enumerate_all)) {
                    for (auto const& name : names) {
                        SoundDevice listed;
                        listed.name = name;
                        listed.path.assign(library_path);
                        listed.can_enumerate_all = can_enumerate_all;
                        devices.push_back(listed);
                    }
                }
                release_openal_library();
            }
        }
        leveled_log()(LogLevel::system, "%s", "Available Devices...\n");
        for (auto const& device : devices) {
            std::string path_text;
            device.path.get_text(path_text);
            if (path_text.empty()) {
                path_text.assign("<system>");
            }
            log_at_level(LogLevel::system)("Device: %s (%s) (Can Enumerate All: %d)\n", device.name.c_str(), path_text.c_str(),
                                            device.can_enumerate_all ? 1 : 0);
        }
    }
    mutex.unlock();
}

void SoundLayerImpl::open_device(std::string const& requested_device, std::string const& options, SoundOpenRequestFlag const* flags,
                                 std::uint32_t requested_offline_frequency) {
    auto const requested_flags = *flags;
    auto const forced = has_flag(requested_flags, SoundOpenRequestFlag::loopback);
    auto const fall_back = !forced ? has_flag(requested_flags, SoundOpenRequestFlag::fall_back)
                                   : (requested_flags & (SoundOpenRequestFlag::fall_back | SoundOpenRequestFlag::internal_library)) !=
                                         SoundOpenRequestFlag::internal_library;
    if (forced) {
        ASSERT(requested_offline_frequency > 0);
    }
    offline_frequency = requested_offline_frequency;
    mutex.lock();
    if (!enabled) {
        FilePath path;
        std::string selected;
        auto openal_device_flags = OpenAlDeviceFlag{};
        if (has_flag(requested_flags, SoundOpenRequestFlag::quiet)) {
            openal_device_flags |= OpenAlDeviceFlag::quiet;
        }
        if (forced) {
            openal_device_flags |= OpenAlDeviceFlag::loopback;
        }
        if (has_flag(requested_flags, SoundOpenRequestFlag::hrtf_off)) {
            openal_device_flags |= OpenAlDeviceFlag::hrtf_off;
        } else if (has_flag(requested_flags, SoundOpenRequestFlag::hrtf_on)) {
            openal_device_flags |= OpenAlDeviceFlag::hrtf_on;
        }
        if (has_flag(requested_flags, SoundOpenRequestFlag::internal_library)) {
            openal_device_flags |= OpenAlDeviceFlag::use_internal_library;
        } else {
            for (auto const& device : sound_devices()) {
                if (fall_back && device.path.text.empty()) {
                    continue;
                }
                if (!options.empty() && !device.can_enumerate_all) {
                    continue;
                }
                if (device.name == requested_device) {
                    selected = device.name;
                    path.assign(device.path);
                    break;
                }
                if (fall_back && !device.path.text.empty() && selected.empty()) {
                    selected = device.name;
                    path.assign(device.path);
                }
            }
        }
        if (has_flag(requested_flags, SoundOpenRequestFlag::rift_audio)) {
            openal_device_flags |= OpenAlDeviceFlag::rift_audio;
        }
        if (create_sound_device(requested_device, options, path, openal_device_flags, static_cast<std::int32_t>(offline_frequency), device_name, device,
                                context) &&
            create_sources()) {
            last_update_milliseconds = static_cast<std::uint32_t>(System::milliseconds());
            device_open = true;
            enabled = true;
            std::atomic_ref{opened}.store(true, std::memory_order_release);
            OpenAlFunctions::instance().al_distance_model(openal::AL_INVERSE_DISTANCE_CLAMPED);
            OpenAlFunctions::instance().al_listener_f(openal::AL_GAIN, 1.0f);
        }
    }
    commands.clear();
    processing_commands.clear();
    mutex.unlock();
}

bool SoundLayerImpl::create_source(SoundSource& source, bool stereo_source, bool streaming_source) {
    source.environment_mix = {};
    source.handle = nullptr;
    source.name = 0;
    source.idle_age = 0;
    source.stereo = false;
    source.streaming = false;
    openal::ALuint name = 0;
    OpenAlFunctions::instance().al_gen_sources(1, &name);
    if (OpenAlFunctions::instance().al_get_error() != openal::AL_NO_ERROR) {
        return false;
    }
    source.name = name;
    source.stereo = stereo_source;
    source.streaming = streaming_source;
    return true;
}

bool SoundLayerImpl::create_sources() {
    OpenAlFunctions::instance().al_get_error();
    stream_source_count = 0;
    if (create_source(stream_sources[0], 1, 1)) {
        stream_source_count = 1;
    }
    mono_source_count = 0;
    if (create_source(mono_sources[0], 0, 0)) {
        mono_source_count = 1;
    }
    stereo_source_count = 0;
    if (create_source(stereo_sources[0], 1, 0)) {
        stereo_source_count = 1;
    }
    while (true) {
        auto const streams = stream_source_count;
        if (streams <= 2) {
            if (!create_source(stream_sources[static_cast<std::size_t>(streams)], 1, 1)) {
                break;
            }
            ++stream_source_count;
        }
        auto const monos = mono_source_count;
        if (monos <= 31) {
            if (!create_source(mono_sources[static_cast<std::size_t>(monos)], 0, 0)) {
                break;
            }
            ++mono_source_count;
            if (stereo_source_count > 15) {
                continue;
            }
        } else if (stereo_source_count >= 16) {
            if (streams >= 3) {
                break;
            }
            continue;
        }
        if (!create_source(stereo_sources[static_cast<std::size_t>(stereo_source_count)], 1, 0)) {
            break;
        }
        ++stereo_source_count;
    }
    log_at_level(LogLevel::verbose)("SoundLayer: %d sources created (%d static mono, %d static stereo, %d stream stereo)\n",
                                   stereo_source_count + mono_source_count + stream_source_count, mono_source_count, stereo_source_count,
                                   stream_source_count);
    if (mono_source_count >= 1 && stereo_source_count >= 1 && stream_source_count > 0) {
        return true;
    }
    log_at_level(LogLevel::warning)("SoundLayer: Not enough sources available\n");
    return false;
}

SoundLayerImpl::~SoundLayerImpl() {
    close();
    if (thread != nullptr) {
        if (std::atomic_ref{running}.exchange(false, std::memory_order_acq_rel)) {
            thread->join();
        }
        thread.reset();
    }
    processing_commands.clear();
    commands.clear();
    environment_effects.reset();
}

bool SoundLayerImpl::close() {
    close_device(true);
    device_flags = {};
    device_options.clear();
    return true;
}

void SoundLayerImpl::delete_sources(SoundSource* sources, std::int32_t& count) {
    if (count < 1) {
        return;
    }
    for (std::int32_t index = 0; index < count; ++index) {
        OpenAlFunctions::instance().al_delete_sources(1, &sources[index].name);
        OpenAlFunctions::instance().check_al_error("alDeleteSources");
        sources[index].name = 0;
    }
    count = 0;
}

void SoundLayerImpl::close_device(bool forget_handles) {
    mutex.lock();
    process_commands();
    command_lock.lock();
    commands.swap(processing_commands);
    command_lock.unlock();
    process_commands();
    command_lock.lock();
    commands.swap(processing_commands);
    command_lock.unlock();
    commands.clear();
    processing_commands.clear();
    if (forget_handles) {
        handles.clear();
        static_buffers.clear();
        registered_handles.clear();
    }
    if (enabled) {
        if (!device_name.empty()) {
            log_at_level(LogLevel::detail)("Closing device: %s\n", device_name.c_str());
        }
        device_open = false;
        environment_effects.reset();
        delete_sources(mono_sources.data(), mono_source_count);
        delete_sources(stereo_sources.data(), stereo_source_count);
        delete_sources(stream_sources.data(), stream_source_count);
        if (openal_library_loaded()) {
            auto const& functions = OpenAlFunctions::instance();
            if (context != nullptr) {
                functions.alc_make_context_current(nullptr);
                functions.alc_destroy_context(context);
                context = nullptr;
            }
            if (device != nullptr) {
                functions.alc_close_device(device);
                device = nullptr;
            }
            release_openal_library();
        }
        device_name.clear();
        enabled = false;
        std::atomic_ref{opened}.store(false, std::memory_order_release);
    }
    mutex.unlock();
}

void SoundLayerImpl::log_thread_id() const {
    if (thread == nullptr) {
        return;
    }
    auto const identifier = std::hash<std::thread::id>{}(thread->handle.get_id());
    log_detail("SoundLayerImplThreadId: %p (%d)\n", reinterpret_cast<void*>(identifier), static_cast<std::int32_t>(identifier));
}

void SoundLayerImpl::render_loopback(std::int32_t channels, std::int32_t frames, std::int16_t* buffer) {
    if (frames < 1) {
        return;
    }
    if (channels != LOOPBACK_CHANNELS) {
        log_error("Channels must be 2\n");
        return;
    }
    if (!enabled || OpenAlFunctions::instance().alc_render_samples == nullptr) {
        auto const sample_count = frames * LOOPBACK_CHANNELS;
        auto const clamped = sample_count > 1 ? sample_count : 1;
        std::memset(buffer, 0, static_cast<std::size_t>(clamped * 2));
        return;
    }
    auto remaining = frames;
    while (true) {
        auto const chunk = remaining < LOOPBACK_RENDER_CHUNK ? remaining : LOOPBACK_RENDER_CHUNK;
        mutex.lock();
        OpenAlFunctions::instance().alc_render_samples(device, buffer, chunk);
        loopback_samples += static_cast<std::uint32_t>(chunk);
        mutex.unlock();
        auto const before = remaining;
        remaining -= chunk;
        if (before >= LOOPBACK_RENDER_CHUNK + 1) {
            System::sleep(7u);
        }
        buffer += chunk * LOOPBACK_CHANNELS;
        if (remaining == 0) {
            return;
        }
    }
}

void add_sound_update_microseconds(std::uint64_t microseconds) {
    std::atomic_ref{sound_update_microseconds_total}.fetch_add(microseconds);
}

std::vector<SoundDevice>& sound_devices() {
    static std::vector<SoundDevice> devices;
    return devices;
}

char const* const* hrtf_status_texts() {
    static constexpr std::array<char const*, 6> TEXTS = {
        "Disabled",
        "Enabled",
        "Disabled because unknown reason",
        "Enabled because it is required",
        "Enabled because headphones detected",
        "Disabled because unsupported format",
    };
    return TEXTS.data();
}

void wait_for_sound_frame() {
    if (fatal_shutdown_on_main_thread() != 0 && is_main_thread()) {
        return;
    }
    sound_frame_semaphore().wait();
}

namespace {
constexpr std::int32_t STREAM_BUFFER_COUNT = 2;
}

void SoundLayerImpl::flush_commands() {
    for (auto round = 0; round < 2; ++round) {
        process_commands();
        command_lock.lock();
        commands.swap(processing_commands);
        command_lock.unlock();
    }
}

void SoundLayerImpl::release_handle_sources() {
    for (auto* handle : handles) {
        if (handle->source != nullptr) {
            handle->release_source();
        }
    }
}

void SoundLayerImpl::collect_buffers(SoundBufferRecords& records) {
    records.records.clear();
    records.environment_effects_active = false;
    for (auto* buffer : static_buffers) {
        records.add(&buffer->name, buffer->name != 0, buffer);
        if (buffer->name != 0) {
            OpenAlFunctions::instance().delete_al_buffer(buffer->name, buffer->static_data);
            buffer->name = 0;
        }
    }
    for (auto* handle : registered_handles) {
        for (auto index = 0; index < STREAM_BUFFER_COUNT; ++index) {
            auto& name = handle->stream_buffers[static_cast<std::size_t>(index)];
            records.add(&name, name != 0, nullptr);
            if (name != 0) {
                OpenAlFunctions::instance().delete_al_buffer(name, false);
            }
            name = 0;
        }
        handle->next_stream_buffer = 0;
    }
    records.environment_effects_active = environment_effects != nullptr;
    records.offline_frequency = offline_frequency;
}

void SoundLayerImpl::restore_buffer(openal::ALuint* address, SoundPlayHandleImpl* stream_play_handle, SoundBufferRecords const& records,
                                    bool* static_data_output) {
    ASSERT(*address == 0);
    auto* const record = records.find(address);
    *static_data_output = false;
    if (record == nullptr) {
        return;
    }
    openal::ALuint created_name = 0;
    openal::ALuint name = 0;
    if (enabled && record->created) {
        OpenAlFunctions::instance().al_gen_buffers(1, &created_name);
        OpenAlFunctions::instance().check_al_error("alGenBuffers");
        name = created_name;
    }
    *address = name;
    if (record->data == nullptr) {
        ASSERT(stream_play_handle != nullptr);
        return;
    }
    ASSERT(stream_play_handle == nullptr);
    if (!enabled) {
        return;
    }
    *static_data_output = static_buffer_data;
    if (!static_buffer_data) {
        OpenAlFunctions::instance().al_buffer_data(name, record->format, record->data, record->size, static_cast<openal::ALsizei>(record->frequency));
        OpenAlFunctions::instance().check_al_error("alBufferData");
        return;
    }
    OpenAlFunctions::instance().al_buffer_data_static(name, record->format, record->data, record->size, static_cast<openal::ALsizei>(record->frequency));
    OpenAlFunctions::instance().check_al_error("alBufferDataStatic");
}

void SoundLayerImpl::restore_buffers(SoundBufferRecords const& records) {
    for (auto* buffer : static_buffers) {
        ASSERT(buffer->name == 0);
        restore_buffer(&buffer->name, nullptr, records, &buffer->static_data);
    }
    for (auto* handle : registered_handles) {
        for (auto index = 0; index < STREAM_BUFFER_COUNT; ++index) {
            auto* const address = &handle->stream_buffers[static_cast<std::size_t>(index)];
            ASSERT(*address == 0);
            auto* const record = records.find(address);
            if (record == nullptr) {
                continue;
            }
            openal::ALuint created_name = 0;
            openal::ALuint name = 0;
            if (enabled && record->created) {
                OpenAlFunctions::instance().al_gen_buffers(1, &created_name);
                OpenAlFunctions::instance().check_al_error("alGenBuffers");
                name = created_name;
            }
            *address = name;
            ASSERT(record->data == nullptr);
        }
    }
    if (!records.environment_effects_active) {
        return;
    }
    SoundLayer* lock = nullptr;
    try {
        set_switch(lock, SoundLayerSwitch::environment_effects, true);
    } catch (...) {
        if (lock != nullptr) {
            lock->unlock();
        }
        throw;
    }
    if (lock != nullptr) {
        lock->unlock();
    }
}

void SoundLayerImpl::reopen_device(std::string const* requested_device, SoundOpenRequestFlag const* requested_flags, std::uint32_t pause_milliseconds) {
    mutex.lock();
    if (!device_options.empty()) {
        mutex.unlock();
        return;
    }
    flush_commands();
    if (enabled) {
        SoundBufferRecords records;
        release_handle_sources();
        std::string const name(requested_device != nullptr ? *requested_device : device_name);
        std::string const options(device_options);
        auto flags = requested_flags != nullptr ? *requested_flags : device_flags;
        collect_buffers(records);
        close_device(false);
        if (pause_milliseconds != 0) {
            System::sleep(pause_milliseconds);
        }
        open_device(name, options, &flags, records.offline_frequency);
        restore_buffers(records);
    }
    mutex.unlock();
}

void SoundLayerImpl::set_loopback(bool new_loopback, std::uint32_t new_offline_frequency) {
    mutex.lock();
    flush_commands();
    if (enabled && loopback != new_loopback) {
        {
            SoundBufferRecords records;
            release_handle_sources();
            if (new_loopback) {
                collect_buffers(records);
                saved_device_name = device_name;
                saved_device_options = device_options;
                saved_device_flags = device_flags;
                close_device(false);
                std::string const name("OpenAL Soft");
                std::string const options;
                auto flags = SoundOpenRequestFlag::fall_back | SoundOpenRequestFlag::loopback | SoundOpenRequestFlag::quiet;
                open_device(name, options, &flags, new_offline_frequency);
                restore_buffers(records);
            } else {
                collect_buffers(records);
                close_device(false);
                auto flags = saved_device_flags | SoundOpenRequestFlag::quiet;
                open_device(saved_device_name, saved_device_options, &flags, 0);
                restore_buffers(records);
            }
        }
        loopback = new_loopback;
    }
    loopback_samples = 0;
    mutex.unlock();
}

StaticSoundBufferImpl* SoundLayerImpl::find_loaded_buffer(FilePath const& path, SoundLoadOption options) const {
    for (auto* buffer : static_buffers) {
        if (same_key(buffer->path, buffer->load_options, path, options)) {
            return buffer;
        }
    }
    return nullptr;
}

bool SoundLayerImpl::is_loading(FilePath const& path, SoundLoadOption options) const {
    return std::any_of(loading_files.begin(), loading_files.end(),
                       [&](StaticSoundLoadKey const& key) { return same_key(key.path, key.options, path, options); });
}

void SoundLayerImpl::erase_loading_key(FilePath const& path, SoundLoadOption options) {
    auto const match = std::find_if(loading_files.begin(), loading_files.end(),
                                    [&](StaticSoundLoadKey const& key) { return same_key(key.path, key.options, path, options); });
    if (match == loading_files.end()) {
        return;
    }
    loading_files.erase(match);
}

bool SoundLayerImpl::same_key(FilePath const& first, SoundLoadOption first_options, FilePath const& second, SoundLoadOption second_options) {
    return first.text == second.text && first_options == second_options;
}
}
