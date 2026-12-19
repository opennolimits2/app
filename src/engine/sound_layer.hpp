#pragma once

#include "engine/flags.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/sound_load_option.hpp"
#include "engine/vector.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct AVStream;
struct FilePath;
struct JobState;
struct SoundPlayHandle;

enum class HrtfMode : std::uint8_t {
    automatic = 0,
    on = 1,
    off = 2,
};

enum class SoundOpenRequestFlag : std::uint32_t {
    fall_back = 0x1,
    rift_audio = 0x2,
    internal_library = 0x4,
    loopback = 0x8,
    quiet = 0x10,
    hrtf_on = 0x20,
    hrtf_off = 0x40,
};

enum class EnvironmentPreset : std::uint8_t {
    none = 0,
    outdoor = 1,
};
}

template <>
inline constexpr bool is_flag_enum<engine::SoundOpenRequestFlag> = true;

namespace engine {

enum class SoundLayerSwitch : std::int32_t {
    paused,
    throttled,
    environment_effects,
};

struct MasterGains {
    float effects = 0;
    float music = 0;
};

struct SoundLayerSyncObject : RefObject {
    std::atomic<bool> synced = false;
};

struct SoundLayer {
    static SoundLayer* instance();
    static std::unique_ptr<SoundLayer>& instance_owner();

    virtual ~SoundLayer() = default;
    virtual bool open(std::string const& requested_device, std::string const& options, SoundOpenRequestFlag const* flags) = 0;
    virtual bool close() = 0;
    virtual bool is_opened() const = 0;
    virtual void device_names(std::vector<std::string>& names) = 0;
    virtual std::string const& name() const = 0;
    virtual void log_thread_id() const = 0;
    virtual void set_environment_preset(SoundLayer*& lock, EnvironmentPreset preset) = 0;
    virtual void process_pending_commands() = 0;
    virtual void sync(SoundLayer*& lock, SoundLayerSyncObject* sync_object) = 0;
    virtual void set_master_gains(SoundLayer*& lock, MasterGains const& gains) = 0;
    virtual MasterGains master_gains(SoundLayer*& lock) = 0;
    virtual void set_listener(SoundLayer*& lock, Matrix4x3rm<float> const& orientation, Vector3<float> const& position,
                              Vector3<float> const& velocity) = 0;
    virtual void set_loopback(bool loopback, std::uint32_t offline_frequency) = 0;
    virtual void set_switch(SoundLayer*& lock, SoundLayerSwitch which, bool enabled) = 0;
    virtual IntrusivePointer<SoundPlayHandle> get_static_sound_from_file(JobState& job, FilePath const& path, SoundLoadOption options) = 0;
    virtual IntrusivePointer<SoundPlayHandle> create_static_sound_from_memory(JobState& job, std::uint8_t const* data, std::uint64_t sample_count,
                                                                          std::uint32_t stereo, std::uint32_t frequency, SoundLoadOption options) = 0;
    virtual IntrusivePointer<SoundPlayHandle> create_stream_handle(AVStream* source) = 0;
    virtual void reopen_device(std::string const* requested_device, SoundOpenRequestFlag const* requested_flags, std::uint32_t pause_milliseconds) = 0;
    virtual bool hrtf_status(bool& hrtf_enabled, std::string& status_text) = 0;
    virtual void render_loopback(std::int32_t channels, std::int32_t frames, std::int16_t* buffer) = 0;
    virtual void set_priority(SoundLayer*& lock, SoundPlayHandle* handle, std::uint8_t priority) = 0;
    virtual bool is_playing(SoundPlayHandle const* handle) const = 0;
    virtual double playback_position(SoundPlayHandle const* handle) const = 0;
    virtual void play(SoundLayer*& lock, SoundPlayHandle* handle, bool looping) = 0;
    virtual void stop(SoundLayer*& lock, SoundPlayHandle* handle) = 0;
    virtual void set_position(SoundLayer*& lock, SoundPlayHandle* handle, Vector3<float> const& position) = 0;
    virtual void set_start_position_locked(SoundLayer*& lock, SoundPlayHandle* handle, bool locked) = 0;
    virtual void set_relative(SoundLayer*& lock, SoundPlayHandle* handle, bool relative) = 0;
    virtual void set_stationary(SoundLayer*& lock, SoundPlayHandle* handle, bool stationary) = 0;
    virtual void set_velocity(SoundLayer*& lock, SoundPlayHandle* handle, Vector3<float> const& velocity) = 0;
    virtual void set_gain(SoundLayer*& lock, SoundPlayHandle* handle, float gain) = 0;
    virtual void set_pitch(SoundLayer*& lock, SoundPlayHandle* handle, float pitch) = 0;
    virtual void set_music(SoundLayer*& lock, SoundPlayHandle* handle, bool music) = 0;
    virtual void set_environment_mix(SoundLayer*& lock, SoundPlayHandle* handle, float direct, float first_send, float second_send) = 0;
    virtual void set_distance_attenuation(SoundLayer*& lock, SoundPlayHandle* handle, float reference_distance, float rolloff_factor) = 0;
    virtual void set_hrtf(SoundLayer*& lock, HrtfMode mode) = 0;
    virtual std::uint64_t static_sound_memory() const = 0;
    virtual void unlock() = 0;
};

struct SoundLockScope {
    SoundLayer* lock = nullptr;

    SoundLockScope() = default;
    SoundLockScope(SoundLockScope const&) = delete;
    SoundLockScope& operator=(SoundLockScope const&) = delete;
    ~SoundLockScope();
};


}
