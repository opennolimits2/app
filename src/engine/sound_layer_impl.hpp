#pragma once

#include "engine/av_stream.hpp"
#include "engine/sound_file.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/mutex.hpp"
#include "engine/openal/openal.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sound_layer.hpp"
#include "engine/spin_lock.hpp"
#include "engine/vector.hpp"
#include "engine/static_sound_buffer_impl.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/environment_effects.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace engine {
enum class OpenAlDeviceFlag : std::uint16_t {
    use_internal_library = 0x1,
    enumerate_all = 0x2,
    rift_audio = 0x4,
    loopback = 0x8,
    quiet = 0x10,
    hrtf_on = 0x20,
    hrtf_off = 0x40,
};

enum class EnvironmentChange {
    preset = 1u << 0,
    mix = 1u << 1,
};
}

template <>
inline constexpr bool is_flag_enum<engine::OpenAlDeviceFlag> = true;

template <>
inline constexpr bool is_flag_enum<engine::EnvironmentChange> = true;

namespace engine {
struct SoundPlayHandleImpl;
struct SoundLayerImpl;
struct Thread;
struct JobState;

struct SoundCommand {
    struct SetEnvironmentEffects {
        bool enabled = false;
    };

    struct SetEnvironmentPreset {
        EnvironmentPreset preset{};
    };

    struct SetListener {
        Matrix4x3rm<float> orientation;
        Vector3<float> position;
        Vector3<float> velocity;
    };

    struct SetPaused {
        bool paused = false;
    };

    struct SetMasterGains {
        MasterGains gains;
    };

    struct SetPosition {
        Vector3<float> position;
    };

    struct SetPriority {
        std::uint8_t priority = 0;
    };

    struct Play {
        bool looping = false;
    };

    struct Stop {};

    struct SetMusic {
        bool music = false;
    };

    struct SetEnvironmentMix {
        Vector3<float> mix;
    };

    struct SetGain {
        float gain = 0;
    };

    struct SetPitch {
        float pitch = 0;
    };

    struct SetDistanceAttenuation {
        float reference_distance = 0;
        float rolloff_factor = 0;
    };

    struct SetStartPositionLocked {
        bool locked = false;
    };

    struct SetRelative {
        bool relative = false;
    };

    struct SetStationary {
        bool stationary = false;
    };

    struct SetVelocity {
        Vector3<float> velocity;
    };

    struct SetThrottled {
        bool throttled = false;
    };

    struct SetDevicePaused {
        bool paused = false;
    };

    struct SetHrtf {
        HrtfMode mode{};
    };

    struct Sync {
        IntrusivePointer<SoundLayerSyncObject> sync_object;
    };

    using Action = std::variant<SetEnvironmentEffects, SetEnvironmentPreset, SetListener, SetPaused, SetMasterGains, SetPosition, SetPriority, Play, Stop,
                                SetMusic, SetEnvironmentMix, SetGain, SetPitch, SetDistanceAttenuation, SetStartPositionLocked, SetRelative, SetStationary,
                                SetVelocity, SetThrottled, SetDevicePaused, SetHrtf, Sync>;

    IntrusivePointer<SoundPlayHandleImpl> handle;
    Action action;

    SoundCommand(SoundPlayHandleImpl* referenced, Action const& requested)
        : handle(IntrusivePointer<SoundPlayHandleImpl>::retained(referenced)), action(requested) {}
};

struct SoundDevice {
    std::string name;
    FilePath path;
    bool can_enumerate_all = false;
};

struct StreamBufferFormat {
    std::uint32_t frequency = 0;
    bool stereo = false;
    bool eight_bit = false;
    openal::ALenum al_format = 0;
};

struct StaticSoundLoadKey {
    FilePath path;
    SoundLoadOption options{};
};

struct DecodedSound {
    std::unique_ptr<std::uint8_t[]> data;
    std::uint32_t sample_count = 0;
    std::uint32_t frequency = 0;
    std::uint8_t bits = 0;
    bool stereo = false;
};

struct SoundSource {
    SoundPlayHandleImpl* handle = nullptr;
    openal::ALuint name = 0;
    std::int32_t idle_age = 0;
    bool stereo = false;
    bool streaming = false;
    Vector3<float> environment_mix;
};

enum class PlaybackState {
    stopped,
    once,
    looping,
};

struct SoundPlayHandleImpl : SoundPlayHandle {
    SoundPlayHandleImpl(SoundLayerImpl* owner, StaticSoundBufferImpl* static_buffer, AVStream* audio_stream,
                        openal::ALuint const* existing_stream_buffers, std::uint8_t initial_priority);
    ~SoundPlayHandleImpl() override;

    std::int32_t frequency = 0;
    std::uint32_t sample_count = 0;
    SoundLayerImpl* layer = nullptr;
    IntrusivePointer<StaticSoundBufferImpl> buffer;
    SoundSource* source = nullptr;
    PlaybackState playback = PlaybackState::stopped;
    openal::ALint sample_offset = 0;
    std::array<openal::ALuint, 2> stream_buffers = {};
    float pitch = 0;
    Vector3<float> position;
    Vector3<float> start_position;
    Vector3<float> velocity;
    std::uint8_t priority = 0;
    float gain = 0;
    float reference_distance = 0;
    float maximum_distance = 0;
    float rolloff_factor = 0;
    Vector3<float> environment_mix;
    float attenuated_gain = 0;
    std::atomic<std::int32_t> pending_commands = 0;
    bool starting = false;
    bool relative = false;
    bool streaming = false;
    bool start_position_locked = false;
    bool stationary = false;
    bool music = false;
    std::uint8_t next_stream_buffer = 0;

    void release_source();
    void attach_source(SoundSource* new_source, Matrix4x3rm<float> const* listener_inverse);
    float distance_attenuated(Vector3<float> const& listener_position, float input_gain) const;
};

struct SoundBufferRecord {
    openal::ALuint* address = nullptr;
    openal::ALenum format = 0;
    std::uint32_t frequency = 0;
    std::int32_t size = 0;
    std::uint8_t* data = nullptr;
    bool created = false;
};

struct SoundBufferRecords {
    std::vector<SoundBufferRecord> records;
    std::uint32_t offline_frequency = 0;
    bool environment_effects_active = false;

    SoundBufferRecord const* find(openal::ALuint const* address) const;
    void add(openal::ALuint* address, bool created, StaticSoundBufferImpl const* buffer);
};

struct SoundLayerImpl : SoundLayer {
    SoundLayerImpl();
    ~SoundLayerImpl() override;
    bool open(std::string const& requested_device, std::string const& options, SoundOpenRequestFlag const* flags) override;
    bool close() override;
    bool is_opened() const override;
    void device_names(std::vector<std::string>& names) override;
    std::string const& name() const override;
    void log_thread_id() const override;
    void set_environment_preset(SoundLayer*& lock, EnvironmentPreset preset) override;
    void process_pending_commands() override;
    void sync(SoundLayer*& lock, SoundLayerSyncObject* sync_object) override;
    void set_master_gains(SoundLayer*& lock, MasterGains const& gains) override;
    MasterGains master_gains(SoundLayer*& lock) override;
    void set_listener(SoundLayer*& lock, Matrix4x3rm<float> const& orientation, Vector3<float> const& position,
                      Vector3<float> const& velocity) override;
    void set_loopback(bool new_loopback, std::uint32_t new_offline_frequency) override;
    void set_switch(SoundLayer*& lock, SoundLayerSwitch which, bool enabled) override;
    IntrusivePointer<SoundPlayHandle> get_static_sound_from_file(JobState& job, FilePath const& path, SoundLoadOption options) override;
    IntrusivePointer<SoundPlayHandle> create_static_sound_from_memory(JobState& job, std::uint8_t const* data, std::uint64_t sample_count,
                                                                  std::uint32_t stereo, std::uint32_t frequency, SoundLoadOption options) override;
    IntrusivePointer<SoundPlayHandle> create_stream_handle(AVStream* source) override;
    void reopen_device(std::string const* requested_device, SoundOpenRequestFlag const* requested_flags, std::uint32_t pause_milliseconds) override;
    bool hrtf_status(bool& hrtf_enabled, std::string& status_text) override;
    void render_loopback(std::int32_t channels, std::int32_t frames, std::int16_t* buffer) override;
    void set_priority(SoundLayer*& lock, SoundPlayHandle* handle, std::uint8_t priority) override;
    bool is_playing(SoundPlayHandle const* handle) const override;
    double playback_position(SoundPlayHandle const* handle) const override;
    void play(SoundLayer*& lock, SoundPlayHandle* handle, bool looping) override;
    void stop(SoundLayer*& lock, SoundPlayHandle* handle) override;
    void set_position(SoundLayer*& lock, SoundPlayHandle* handle, Vector3<float> const& position) override;
    void set_start_position_locked(SoundLayer*& lock, SoundPlayHandle* handle, bool locked) override;
    void set_relative(SoundLayer*& lock, SoundPlayHandle* handle, bool relative) override;
    void set_stationary(SoundLayer*& lock, SoundPlayHandle* handle, bool stationary) override;
    void set_velocity(SoundLayer*& lock, SoundPlayHandle* handle, Vector3<float> const& velocity) override;
    void set_gain(SoundLayer*& lock, SoundPlayHandle* handle, float gain) override;
    void set_pitch(SoundLayer*& lock, SoundPlayHandle* handle, float pitch) override;
    void set_music(SoundLayer*& lock, SoundPlayHandle* handle, bool music) override;
    void set_environment_mix(SoundLayer*& lock, SoundPlayHandle* handle, float direct, float first_send, float second_send) override;
    void set_distance_attenuation(SoundLayer*& lock, SoundPlayHandle* handle, float reference_distance, float rolloff_factor) override;
    void set_hrtf(SoundLayer*& lock, HrtfMode mode) override;
    std::uint64_t static_sound_memory() const override;
    void unlock() override;

    openal::Device* device = nullptr;
    openal::Context* context = nullptr;
    std::string device_name;
    std::vector<StaticSoundBufferImpl*> static_buffers;
    std::vector<StaticSoundLoadKey> loading_files;
    std::array<SoundSource, 0x20> mono_sources;
    std::array<SoundSource, 0x10> stereo_sources;
    std::array<SoundSource, 0x3> stream_sources;
    std::int32_t mono_source_count = 0;
    std::int32_t stereo_source_count = 0;
    std::int32_t stream_source_count = 0;
    std::unique_ptr<Thread> thread;
    Mutex mutex;
    std::vector<SoundPlayHandleImpl*> handles;
    std::vector<SoundPlayHandleImpl*> registered_handles;
    std::unique_ptr<EnvironmentEffects> environment_effects;
    std::uint32_t last_update_milliseconds = 0;
    std::uint32_t loopback_samples = 0;
    Matrix4x3rm<float> listener_orientation;
    Vector3<float> listener_position;
    Vector3<float> listener_velocity;
    EnvironmentPreset environment_preset{};
    EnvironmentChange environment_changes{};
    float effects_gain = 0;
    float music_gain = 0;
    MasterGains requested_gains = {.effects = 1, .music = 1};
    std::uint32_t offline_frequency = 0;
    bool enabled = false;
    mutable bool opened = false;
    bool loopback = false;
    bool paused = false;
    bool throttled = false;
    bool device_paused = false;
    bool static_buffer_data = false;
    bool running = false;
    bool device_open = false;
    std::vector<SoundCommand> commands;
    std::vector<SoundCommand> processing_commands;
    SpinLock command_lock;
    SoundOpenRequestFlag device_flags{};
    std::string device_options;
    std::string saved_device_name;
    std::string saved_device_options;
    SoundOpenRequestFlag saved_device_flags{};

    IntrusivePointer<StaticSoundBufferImpl> create_static_buffer(JobState& job, std::uint8_t const* copied_data, std::unique_ptr<std::uint8_t[]>& adopted_data,
                                                             std::uint32_t bits, std::uint64_t sample_count, std::uint32_t stereo,
                                                             std::uint32_t frequency);
    void push_command(SoundLayer*& lock, SoundPlayHandleImpl* handle, SoundCommand::Action const& action);

    void set_source_gain(SoundPlayHandleImpl* handle, float new_gain) const;
    void set_source_music(SoundPlayHandleImpl* handle, bool new_music) const;
    void apply_master_gains(float new_effects_gain, float new_music_gain);
    SoundPlayHandleImpl* find_replaceable_handle(bool streaming, bool stereo, SoundPlayHandleImpl const* excluded, std::uint8_t priority,
                                                 float gain_threshold) const;
    void stop_handle(SoundPlayHandleImpl* handle);
    void detach_handle(SoundPlayHandleImpl* handle);
    float compute_attenuated_gain(SoundPlayHandleImpl const& handle) const;

    void collect_buffers(SoundBufferRecords& records);
    void restore_buffers(SoundBufferRecords const& records);
    void restore_buffer(openal::ALuint* address, SoundPlayHandleImpl* stream_play_handle, SoundBufferRecords const& records,
                        bool* static_data_output);

    void process_commands();
    void start_playing(SoundPlayHandleImpl* handle, bool looping);
    SoundSource* acquire_source(SoundPlayHandleImpl* handle);
    void refill_stream(SoundPlayHandleImpl* handle, float time_step);
    std::int32_t fill_stream_buffer(AVStream* stream, bool looping, openal::ALuint buffer);
    void update_streams(std::vector<SoundPlayHandleImpl*>& streaming, float time_step);
    void apply_hrtf(HrtfMode mode);
    void enable_environment_effects(bool effects_enabled);
    void list_devices();
    void open_device(std::string const& requested_device, std::string const& options, SoundOpenRequestFlag const* flags,
                     std::uint32_t requested_offline_frequency);
    void close_device(bool forget_handles);
    bool create_sources();
    static bool create_source(SoundSource& source, bool stereo_source, bool streaming_source);
    static void delete_sources(SoundSource* sources, std::int32_t& count);
    void remove_playing_handle(SoundPlayHandleImpl* handle);
    void pause_all(bool pause);
    void apply_pitch(SoundPlayHandleImpl* handle, float value);
    void apply_distance_attenuation(SoundPlayHandleImpl* handle, SoundCommand::SetDistanceAttenuation const& attenuation);
    void skip_stream(SoundPlayHandleImpl* handle, float time_step);
    void run();
    void update(std::vector<SoundPlayHandleImpl*>& streaming);
    void remove_playing_handle_at(std::size_t index);
    void release_silent_sources();
    void attach_audible_handles(float time_step);
    void place_sources(float inverse_time_step);
    Vector3<float> listener_relative_velocity(SoundPlayHandleImpl const& handle, float inverse_time_step) const;
    static void age_idle_sources(SoundSource* sources, std::int32_t count);
    static SoundSource* longest_idle_source(SoundSource* sources, std::int32_t count);
    static std::int32_t upload_stream_buffer(openal::ALuint buffer, StreamBufferFormat const& format, std::uint8_t const* decoded,
                                             std::uint8_t* converted, std::int32_t filled);
    void flush_commands();
    void release_handle_sources();
    StaticSoundBufferImpl* find_loaded_buffer(FilePath const& path, SoundLoadOption options) const;
    bool is_loading(FilePath const& path, SoundLoadOption options) const;
    void erase_loading_key(FilePath const& path, SoundLoadOption options);

private:
    static void set_sources_gain(SoundSource const* sources, std::int32_t count, float const& master_gain, float SoundPlayHandleImpl::* handle_gain);
    static bool same_key(FilePath const& first, SoundLoadOption first_options, FilePath const& second, SoundLoadOption second_options);
};

inline std::uint64_t static_sound_memory_bytes = 0;
char const* const* hrtf_status_texts();
char const* const* device_hrtf_status_texts();
void add_sound_update_microseconds(std::uint64_t microseconds);
std::vector<SoundDevice>& sound_devices();
bool create_sound_device(std::string const& requested_device, std::string const& options, FilePath const& path, OpenAlDeviceFlag const& device_options,
                         std::int32_t frequency, std::string& device_name, openal::Device*& device, openal::Context*& context);
std::string newline_separated(char const* text);
void load_device_extensions(openal::Device* device, bool skip_soft_extensions);
void load_buffer_extensions();
inline std::uint64_t sound_update_microseconds_total = 0;
void wait_for_sound_frame();
}
