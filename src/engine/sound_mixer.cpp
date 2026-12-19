#include "engine/sound_mixer.hpp"

#include "engine/allege.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/reverb.hpp"
#include "engine/scalar_math.hpp"
#include "engine/sound_mixer_buffer.hpp"
#include "engine/sound_mixer_filter.hpp"
#include "engine/sound_mixer_source.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>

namespace engine {
namespace {
constexpr std::int32_t RENDER_CHUNK_FRAMES = 0x1000;
constexpr std::int32_t eight_bits = 8;
constexpr std::uint8_t UNSIGNED_EIGHT_BIT_BIAS = 0x80;
constexpr double REFERENCE_SAMPLE_RATE = 44100.0;

constexpr auto SAMPLE_NORMALIZATION = 0.00003051851f;
constexpr auto FRACTION_SCALE = 0.000015259022f;

class MixerAccess {
    std::shared_ptr<SoundMixer> owner;

public:
    explicit MixerAccess(std::weak_ptr<SoundMixer> const& weak) : owner(weak.lock()), mixer(owner.get()) {
        if (mixer != nullptr) {
            mixer->mutex.lock();
        }
    }

    MixerAccess(MixerAccess const&) = delete;
    MixerAccess& operator=(MixerAccess const&) = delete;

    ~MixerAccess() {
        if (mixer != nullptr) {
            mixer->mutex.unlock();
        }
    }

    SoundMixer* mixer = nullptr;
};

}

SoundMixerSource::FlagRead SoundMixerSource::read_flag(bool SoundMixerSource::*member) const {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return {.locked = false, .value = false};
    }
    return {.locked = true, .value = this->*member};
}

float SoundMixer::normalize_sample(float value) {
    auto const scaled = value * SAMPLE_NORMALIZATION;
    auto const limited = std::fmin(scaled, 1.0f);
    return scaled > -1.0f ? limited : -1.0f;
}

std::int16_t SoundMixer::quantize(float value) {
    auto const limited = std::fmin(value, 1.0f);
    auto const scaled = limited * 32767.0f;
    auto const selected = value > -1.0f ? scaled : -32767.0f;
    auto const rounding = selected < 0.0f ? -0.49999988f : 0.5f;
    auto integer = saturating_truncation(selected + rounding);
    integer = integer < 0x7fff ? integer : 0x7fff;
    integer = integer > -0x8000 ? integer : -0x8000;
    return static_cast<std::int16_t>(integer);
}

bool SoundMixer::source_precedes(SoundMixerSource* first, SoundMixerSource* second) {
    if (first->is_playing()) {
        if (!second->is_playing()) {
            return true;
        }
    }
    auto const first_playing = first->is_playing();
    auto const second_playing = second->is_playing();
    if (first_playing != second_playing) {
        return false;
    }
    if (first->priority > second->priority) {
        return true;
    }
    if (first->priority != second->priority) {
        return false;
    }
    return first->gain > second->gain;
}

SoundMixer::SoundMixer(bool loopback_mixer, std::int32_t mixer_frequency) {
    sample_rate = 0.0;
    frequency = mixer_frequency;
    master_volume = 1.0f;
    loopback = loopback_mixer;
    environment_enabled = false;
    sources_changed = false;
    reverb = std::make_unique<Reverb>();
    ASSERT(loopback_mixer);
    started = false;
}

SoundMixer::~SoundMixer() = default;

bool SoundMixer::initialize() {
    if (backend != nullptr) {
        if (!backend->query(&render_for_backend, this)) {
            return false;
        }
        sample_rate = static_cast<double>(backend->frequency());
        started = true;
        backend->prepare();
    } else {
        if (!loopback) {
            return false;
        }
        sample_rate = static_cast<double>(frequency);
        started = true;
    }
    auto const scale = sample_rate == REFERENCE_SAMPLE_RATE ? 1.0f : static_cast<float>(sample_rate / REFERENCE_SAMPLE_RATE);
    std::array<std::uint32_t, 4> delays;
    for (std::size_t index = 0; index != 4; ++index) {
        delays[index] = saturating_unsigned_truncation(std::array{696.0f, 983.0f, 2247.0f, 3111.0f}[index] * scale);
    }
    auto const low_time = scale * 8500.0f;
    auto const high_time = scale * 1200.0f;
    auto const frequency_scaled = scale * 20000.0f;
    reverb->allocate_lines(delays);
    reverb->set_mixing_matrix(6);
    reverb->set_decay_times(low_time, high_time);
    reverb->set_input_angles(0.0f, 90.0f);
    reverb->set_modulation(frequency_scaled, 0.3f);
    reverb->set_gains(0.0f, 1.0f);
    return true;
}

bool SoundMixer::stop_backend() {
    if (backend == nullptr) {
        if (!loopback) {
            return false;
        }
        started = false;
        return true;
    }
    if (started && !loopback) {
        backend->pause();
        started = false;
        return backend->close();
    }
    started = false;
    return backend->close();
}

void SoundMixer::render_samples(std::int32_t channels, std::int32_t frames, std::int16_t* output) {
    if (!started) {
        return;
    }
    if (!loopback) {
        return;
    }
    render(channels, frames, output);
}

void SoundMixer::play_sources(std::int32_t count, SoundMixerSource* const* selected) {
    MutexScope const scope(mutex);
    for (std::int32_t index = 0; index < count; ++index) {
        selected[index]->play();
    }
}

void SoundMixer::stop_sources(std::int32_t count, SoundMixerSource* const* selected) {
    MutexScope const scope(mutex);
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const source = selected[index];
        MixerAccess const access(source->mixer);
        if (access.mixer != nullptr) {
            source->playing = false;
            access.mixer->sources_changed = true;
        }
    }
}

void SoundMixer::render(std::int32_t channels, std::int32_t frames, std::int16_t* output) {
    if (frames < 1) {
        return;
    }
    if (channels != 2) {
        auto const samples = static_cast<std::int32_t>(static_cast<std::uint32_t>(frames) * static_cast<std::uint32_t>(channels));
        std::memset(output, 0, static_cast<std::size_t>(static_cast<std::int64_t>(samples) << 1));
        return;
    }
    MutexScope const scope(mutex);
    if (sources_changed) {
        std::sort(sources.begin(), sources.end(), source_precedes);
        sources_changed = false;
    }
    std::array<float, 0x2000> dry;
    std::array<float, 0x2000> environment;
    auto remaining = frames;
    auto* cursor = output;
    while (true) {
        auto const chunk = remaining < RENDER_CHUNK_FRAMES ? remaining : RENDER_CHUNK_FRAMES;
        auto const sample_count = chunk * 2;
        auto const byte_count = static_cast<std::size_t>(sample_count) * sizeof(float);
        std::memset(dry.data(), 0, byte_count);
        std::memset(environment.data(), 0, byte_count);
        auto* const sources_first = sources.data();
        auto* const sources_last = sources.data() + sources.size();
        std::int32_t mixed_sources = 0;
        for (auto* entry = sources_first; entry != sources_last; ++entry) {
            auto* const source = *entry;
            auto const playing = source->read_flag(&SoundMixerSource::playing);
            if (!playing.locked || !playing.value) {
                break;
            }
            auto const paused = source->read_flag(&SoundMixerSource::paused);
            if (paused.locked && paused.value) {
                continue;
            }
            if (mixed_sources > 0x1f) {
                auto left_in_chunk = chunk;
                while (true) {
                    if (!source->playing) {
                        break;
                    }
                    SoundMixerBuffer* current = nullptr;
                    SoundMixerBuffer* following = nullptr;
                    std::uint32_t current_position;
                    std::uint32_t following_position;
                    std::uint16_t fraction;
                    if (source->next_sample(this, &current, &following, &current_position, &following_position, &fraction)) {
                        auto const now = current->read_sample_pair(current_position);
                        auto const next = following->read_sample_pair(following_position);
                        auto const t = static_cast<float>(fraction) * FRACTION_SCALE;
                        auto const complement = 1.0f - t;
                        auto const next_right = static_cast<float>(next.right);
                        auto const current_right = static_cast<float>(now.right);
                        auto right_value = t * next_right;
                        right_value = current_right * complement + right_value;
                        right_value = source->channel_gains[1] * right_value;
                        right_value = right_value * SAMPLE_NORMALIZATION;
                        auto const right_limited = std::fmin(right_value, 1.0f);
                        right_value = right_value > -1.0f ? right_limited : -1.0f;
                        if (source->left_filter.enabled) {
                            auto const current_left = static_cast<float>(now.left);
                            auto const next_left = static_cast<float>(next.left);
                            auto const scaled_next = t * next_left;
                            auto left_value = current_left * complement + scaled_next;
                            left_value = left_value * source->channel_gains[0];
                            left_value = left_value * SAMPLE_NORMALIZATION;
                            auto const left_limited = std::fmin(left_value, 1.0f);
                            left_value = left_value > -1.0f ? left_limited : -1.0f;
                            source->left_filter.filter_sample(left_value);
                        }
                        if (source->right_filter.enabled) {
                            source->right_filter.filter_sample(right_value);
                        }
                    }
                    --left_in_chunk;
                    if (left_in_chunk == 0) {
                        break;
                    }
                }
                ++mixed_sources;
                continue;
            }
            if (!source->playing) {
                ++mixed_sources;
                continue;
            }
            auto* dry_cursor = dry.data();
            auto* environment_cursor = !environment_enabled ? nullptr : environment.data();
            auto left_in_chunk = chunk - 1;
            bool produce = true;
            while (produce) {
                SoundMixerBuffer* current = nullptr;
                SoundMixerBuffer* following = nullptr;
                std::uint32_t current_position;
                std::uint32_t following_position;
                std::uint16_t fraction;
                if (source->next_sample(this, &current, &following, &current_position, &following_position, &fraction)) {
                    auto const now = current->read_sample_pair(current_position);
                    auto const next = following->read_sample_pair(following_position);
                    auto const t = static_cast<float>(fraction) * FRACTION_SCALE;
                    auto const complement = 1.0f - t;
                    auto const next_left = static_cast<float>(next.left);
                    auto const next_right = static_cast<float>(next.right);
                    auto const current_left = static_cast<float>(now.left);
                    auto const current_right = static_cast<float>(now.right);
                    auto left_value = t * next_left;
                    left_value = current_left * complement + left_value;
                    auto right_value = t * next_right;
                    right_value = current_right * complement + right_value;
                    auto const left_panned = source->channel_gains[0] * left_value;
                    auto const right_panned = source->channel_gains[1] * right_value;
                    auto left_out = normalize_sample(left_panned);
                    auto right_out = normalize_sample(right_panned);
                    if (source->left_filter.enabled) {
                        left_out = source->left_filter.filter_sample(left_out);
                    }
                    if (source->right_filter.enabled) {
                        right_out = source->right_filter.filter_sample(right_out);
                    }
                    auto const send = source->environment_send;
                    std::array<float, 2> const dry_pair = {left_out, right_out};
                    std::array<float, 2> const send_pair = {left_out * send, right_out * send};
                    auto const dry_factor = 1.0f - send;
                    std::array<float, 2> const through_pair = {left_out * dry_factor, right_out * dry_factor};
                    auto const no_send = !(send > 0.0f);
                    std::array<float, 2> const environment_part = no_send ? std::array<float, 2>{0.0f, 0.0f} : send_pair;
                    std::array<float, 2> const dry_part = no_send ? dry_pair : through_pair;
                    dry_cursor[0] = dry_part[0] + dry_cursor[0];
                    dry_cursor[1] = dry_part[1] + dry_cursor[1];
                    dry_cursor += 2;
                    if (environment_cursor != nullptr) {
                        environment_cursor[0] = environment_part[0] + environment_cursor[0];
                        environment_cursor[1] = environment_part[1] + environment_cursor[1];
                        environment_cursor += 2;
                    }
                }
                while (true) {
                    if (left_in_chunk == 0) {
                        produce = false;
                        break;
                    }
                    auto const still_playing = source->playing;
                    --left_in_chunk;
                    if (still_playing) {
                        break;
                    }
                }
            }
            ++mixed_sources;
        }
        SoundMixer::ReverbSoundBufferAdapter adapter(environment.data(), static_cast<std::uint32_t>(chunk));
        reverb->process(&adapter);
        auto const sample_total = static_cast<std::int64_t>(sample_count);
        auto const loop_count = sample_total > 1 ? sample_total : 1;
        if (environment_enabled && remaining >= 1) {
            for (std::int64_t index = 0; index != loop_count; ++index) {
                dry[static_cast<std::size_t>(index)] = environment[static_cast<std::size_t>(index)] + dry[static_cast<std::size_t>(index)];
            }
        }
        if (remaining >= 1) {
            for (std::int64_t index = 0; index != loop_count; ++index) {
                cursor[index] = quantize(dry[static_cast<std::size_t>(index)]);
            }
        }
        cursor += sample_total;
        remaining -= chunk;
        if (remaining == 0) {
            break;
        }
    }
}

bool SoundMixerSource::is_playing() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return false;
    }
    return playing;
}

void SoundMixerSource::play() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    if (mode == SoundBufferMode::static_buffer) {
        if (static_buffer == nullptr) {
            return;
        }
    } else if (mode == SoundBufferMode::queued) {
        auto const queued = static_cast<std::uint64_t>(queue.size());
        if (!(queue_position < queued)) {
            return;
        }
    } else {
        return;
    }
    playing = true;
    paused = false;
    access.mixer->sources_changed = true;
}

void SoundMixerSource::stop() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    playing = false;
    access.mixer->sources_changed = true;
}

void SoundMixerSource::pause() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    paused = true;
    access.mixer->sources_changed = true;
}

void SoundMixerSource::set_static_buffer(RefObject* buffer, bool stereo_buffer) {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    if (static_buffer.get() != buffer) {
        static_buffer = IntrusivePointer<RefObject>::retained(buffer);
    }
    if (buffer != nullptr) {
        mode = SoundBufferMode::static_buffer;
        stereo = stereo_buffer;
        queue.clear();
        queue_position = 0;
    } else {
        stereo = false;
    }
    sample_position = 0;
    sample_fraction = 0;
}

bool SoundMixerSource::queue_buffer(RefObject* buffer, bool stereo_buffer) {
    auto* const data = static_cast<SoundMixerBuffer*>(buffer);
    if (buffer == nullptr || data->queued) {
        return false;
    }
    if (data->data.empty()) {
        return false;
    }
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return false;
    }
    mode = SoundBufferMode::queued;
    stereo = stereo_buffer;
    if (static_buffer != nullptr) {
        static_buffer.reset();
        sample_position = 0;
        sample_fraction = 0;
    }
    if (std::ranges::find(queue, buffer, &IntrusivePointer<RefObject>::get) != queue.end()) {
        return false;
    }
    data->queued = true;
    queue.push_back(IntrusivePointer<RefObject>::retained(buffer));
    return true;
}

IntrusivePointer<RefObject> SoundMixerSource::unqueue_buffer() {
    IntrusivePointer<RefObject> result;
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return result;
    }
    if (mode == SoundBufferMode::queued) {
        if (playing) {
            if (queue_position != 0 && !queue.empty()) {
                result = queue.front();
                static_cast<SoundMixerBuffer*>(result.get())->queued = false;
                queue_position = queue_position - 1;
                queue.erase(queue.begin());
            }
        } else if (!queue.empty()) {
            result = queue.front();
            static_cast<SoundMixerBuffer*>(result.get())->queued = false;
            if (queue_position != 0) {
                queue_position = queue_position - 1;
            }
            queue.erase(queue.begin());
        }
    }
    stereo = false;
    return result;
}

void SoundMixerSource::set_pitch(float new_pitch) {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    if (pitch == new_pitch) {
        return;
    }
    pitch = new_pitch;
    update_doppler();
}

void SoundMixerSource::set_reference_distance(float distance) {
    auto const bounded = std::fmax(distance, 0.0f);
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    if (reference_distance == bounded) {
        return;
    }
    reference_distance = bounded;
    update_pan(access.mixer);
}

void SoundMixerSource::set_maximum_distance(float distance) {
    auto const bounded = std::fmax(distance, 0.0f);
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    if (maximum_distance == bounded) {
        return;
    }
    maximum_distance = bounded;
    update_pan(access.mixer);
}

float SoundMixerSource::get_maximum_distance() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return 0.0f;
    }
    return maximum_distance;
}

void SoundMixerSource::set_rolloff_factor(float factor) {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    if (rolloff_factor == factor) {
        return;
    }
    rolloff_factor = factor;
    update_pan(access.mixer);
}

void SoundMixerSource::set_velocity(std::array<float, 3> const* new_velocity) {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    if ((*new_velocity)[0] == velocity[0] && (*new_velocity)[1] == velocity[1] && (*new_velocity)[2] == velocity[2]) {
        return;
    }
    velocity = *new_velocity;
    update_doppler();
}

void SoundMixerSource::set_position(std::array<float, 3> const* new_position) {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    if ((*new_position)[0] == position[0] && (*new_position)[1] == position[1] && (*new_position)[2] == position[2]) {
        return;
    }
    position = *new_position;
    update_pan(access.mixer);
    update_doppler();
}

void SoundMixerSource::set_sample_offset(std::int32_t offset) {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    sample_position = static_cast<std::uint32_t>(offset > 0 ? offset : 0);
    sample_fraction = 0;
}

std::int32_t SoundMixerSource::get_sample_offset() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return 0;
    }
    return static_cast<std::int32_t>(sample_position);
}

std::uint32_t SoundMixerSource::get_processed_count() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return 0;
    }
    return static_cast<std::uint32_t>(queue_position);
}

std::uint64_t SoundMixerSource::get_queued_count() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return 0;
    }
    return static_cast<std::uint64_t>(queue.size());
}

void SoundMixerSource::set_gain(float new_gain) {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    if (gain == new_gain) {
        return;
    }
    access.mixer->sources_changed = true;
    gain = new_gain;
    update_pan(access.mixer);
}

void SoundMixerSource::set_looping(bool new_looping) {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return;
    }
    looping = new_looping;
}

void SoundMixerBuffer::set_data(void const* source, std::int32_t channel_count, std::int32_t bits_per_sample, std::int32_t sample_frequency,
                                std::int32_t frame_count) {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr || queued) {
        return;
    }
    auto const bytes_per_sample = bits_per_sample / 8;
    auto const size = static_cast<std::uint32_t>(bytes_per_sample) * static_cast<std::uint32_t>(channel_count) * static_cast<std::uint32_t>(frame_count);
    if (data.size() != size) {
        data.assign(size, 0);
    }
    channels = static_cast<std::uint8_t>(channel_count);
    bits = bits_per_sample;
    frequency = sample_frequency;
    frames = frame_count;
    if (size == 0) {
        return;
    }
    if (source != nullptr) {
        if (bits_per_sample == eight_bits) {
            auto const* const input = static_cast<std::uint8_t const*>(source);
            for (std::uint64_t index = 0; index != size; ++index) {
                data[index] = input[index] ^ UNSIGNED_EIGHT_BIT_BIAS;
            }
        } else {
            std::memcpy(data.data(), source, size);
        }
    } else if (bits_per_sample == eight_bits) {
        std::memset(data.data(), UNSIGNED_EIGHT_BIT_BIAS, size);
    } else {
        std::memset(data.data(), 0, size);
    }
}

std::int32_t SoundMixerBuffer::get_frequency() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return 0;
    }
    return frequency;
}

std::int32_t SoundMixerBuffer::get_bits() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return 0;
    }
    return bits;
}

std::int32_t SoundMixerBuffer::get_channels() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return 0;
    }
    return channels;
}

std::int32_t SoundMixerBuffer::get_size() {
    MixerAccess const access(mixer);
    if (access.mixer == nullptr) {
        return 0;
    }
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(data.size()));
}

void SoundMixer::render_for_backend(SoundMixer* mixer, std::int32_t channels, std::int32_t frames, std::int16_t* output) {
    mixer->render(channels, frames, output);
}

std::shared_ptr<SoundMixer> SoundMixer::acquire(bool loopback_mixer, std::int32_t frequency) {
    static std::weak_ptr<SoundMixer> instance;
    auto result = instance.lock();
    if (result != nullptr) {
        return result;
    }
    result.reset(new SoundMixer(loopback_mixer, frequency));
    instance = result;
    return result;
}

namespace {
constexpr std::uint32_t ADAPTER_CHANNEL_COUNT = 2;
}

SoundMixer::ReverbSoundBufferAdapter::ReverbSoundBufferAdapter(float* samples, std::uint32_t frame_count) : samples(samples), frame_count(frame_count) {}

std::uint32_t SoundMixer::ReverbSoundBufferAdapter::get_frame_count() const {
    return frame_count;
}

std::uint32_t SoundMixer::ReverbSoundBufferAdapter::get_channel_count() const {
    return ADAPTER_CHANNEL_COUNT;
}

float* SoundMixer::ReverbSoundBufferAdapter::get_first_channel() const {
    return samples;
}

float* SoundMixer::ReverbSoundBufferAdapter::get_second_channel() const {
    return samples + 1;
}
}
