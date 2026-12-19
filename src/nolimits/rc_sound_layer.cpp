#include "nolimits/rc_sound_layer.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/sound_file.hpp"
#include "engine/sound_file_av_stream.hpp"
#include "engine/sound_layer.hpp"
#include "engine/sound_layer_impl.hpp"
#include "engine/sound_play_handle.hpp"
#include "nolimits/foot_step_sound_loading.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rc_sound_loading.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/sound_listener.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t NO_ENVIRONMENT = -1;

engine::Matrix4x3rm<float> rotation_inverse(engine::Matrix4x3rm<float> const& orientation) {
    auto const& rows = orientation.rows;
    return {.rows = {{
                {rows[0][0], rows[1][0], rows[2][0], 0},
                {rows[0][1], rows[1][1], rows[2][1], 0},
                {rows[0][2], rows[1][2], rows[2][2], 0},
            }}};
}

}

std::size_t RCSoundLayer::Impl::count_living_sounds(std::vector<std::weak_ptr<RCAbstractSound>> const& references) {
    std::size_t count = 0;
    for (auto const& reference : references) {
        if (reference.lock() != nullptr) {
            ++count;
        }
    }
    return count;
}

void RCSoundLayer::Impl::commit_sounds(std::vector<std::weak_ptr<RCAbstractSound>> const& references, float time_step, Park const* park,
                                         SoundListener const& listener, bool muted, engine::SoundLayer* sound_layer) {
    for (auto const& reference : references) {
        if (auto const sound = reference.lock()) {
            sound->commit(time_step, park, &listener, muted, sound_layer);
        }
    }
}

void RCSoundLayer::Impl::commit(Park const* park, engine::Matrix4x3rm<float> const& orientation, engine::Vector3<float> const& position,
                                  engine::Vector3<float> const& velocity, bool use_environment, bool ignore_velocity, bool muted, float time_step) {
    auto index = NO_ENVIRONMENT;
    auto strength = 0.0f;
    auto listener_strength = 0.0f;
    if (park != nullptr && use_environment && park->find_sound_environment(1, position, index, strength)) {
        auto const scaled = strength * 0.125f;
        listener_strength = scaled > 0 ? std::fmin(scaled, 1.0f) : 0.0f;
    }
    set_listener_environment(listener_strength, index);
    auto* const sound_layer = layer;
    if (sound_layer == nullptr) {
        return;
    }
    engine::SoundLayer* lock = nullptr;
    sound_layer->set_listener(lock, orientation, position, velocity);
    sound_layer->set_switch(lock, engine::SoundLayerSwitch::paused, muted);
    if (lock != nullptr) {
        lock->unlock();
    }
    SoundListener const listener = {
        .orientation = orientation,
        .inverse_orientation = rotation_inverse(orientation),
        .position = position,
        .velocity = ignore_velocity ? engine::Vector3<float>{} : velocity,
    };
    mutex.lock();
    commit_sounds(sounds, time_step, park, listener, muted, sound_layer);
    commit_sounds(ambient_sounds, time_step, park, listener, muted, sound_layer);
    mutex.unlock();
    if (!environment_changed) {
        return;
    }
    if (auto* const current_layer = layer; current_layer != nullptr && settings()->sound_eax) {
        engine::SoundLayer* preset_lock = nullptr;
        auto const preset = environment_index != NO_ENVIRONMENT ? engine::EnvironmentPreset::outdoor : engine::EnvironmentPreset::none;
        current_layer->set_environment_preset(preset_lock, preset);
        if (preset_lock != nullptr) {
            preset_lock->unlock();
        }
    }
    environment_changed = false;
}

void RCSoundLayer::Impl::CommitRunnable::run() {
    owner->commit(park, orientation, position, velocity, use_environment, ignore_velocity, muted, time_step);
}

void RCSoundLayer::commit(Park const* park, engine::Matrix4x3rm<float> const& orientation, engine::Vector3<float> const& position,
                            engine::Vector3<float> const& velocity, bool use_environment, bool ignore_velocity, bool muted, float time_step) {
    auto* const owner = impl.get();
    if (owner->commit_pending) {
        return;
    }
    auto* const runnable = owner->commit_runnable.get();
    runnable->park = park;
    runnable->orientation = orientation;
    runnable->position = position;
    runnable->velocity = velocity;
    runnable->use_environment = use_environment;
    runnable->ignore_velocity = ignore_velocity;
    runnable->muted = muted;
    runnable->time_step = time_step;
    runnable->enqueue(engine::BackgroundJobPriority::urgent);
    owner->commit_pending = true;
}

bool RCSoundLayer::initialize(engine::SoundLayer* layer) {
    auto* const state = impl.get();
    engine::log_leveled(engine::LogLevel::detail, "%s", "NLRCSoundLayer::init...\n");
    auto* const previous = state->layer;
    if (previous != nullptr) {
        engine::log_error("Error: sound layer was not deinitialized!\n");
    } else {
        state->layer = layer;
        state->environment_strength = 0.0f;
        state->environment_index = NO_ENVIRONMENT;
        state->environment_changed = true;
    }
    return previous == nullptr;
}

bool RCSoundLayer::deinitialize() {
    impl->deinitialize();
    return true;
}

void RCSoundLayer::Impl::deinitialize() {
    engine::log_leveled(engine::LogLevel::detail, "%s", "NLRCSoundLayer::deinit...\n");
    if (auto const count = count_living_sounds(sounds); count != 0) {
        engine::log_warning("NLRCSoundLayer still contains %zu play handles\n", count);
    }
    sounds.clear();
    if (auto const count = count_living_sounds(ambient_sounds); count != 0) {
        engine::log_warning("NLRCSoundLayer still contains %zu ambient sound handles\n", count);
    }
    ambient_sounds.clear();
    layer = nullptr;
}

void RCSoundLayer::wait_for_commit() {
    auto* const owner = impl.get();
    if (!owner->commit_pending) {
        return;
    }
    owner->commit_runnable->wait_until_finished();
    owner->commit_pending = false;
}

RCSoundLayer::Impl::CommitRunnable::CommitRunnable(Impl* owning_layer) : owner(owning_layer) {}

RCSoundLayer::Impl::Impl() : commit_runnable(new CommitRunnable(this)) {}

RCSoundLayer::Impl::~Impl() {
    if (commit_pending) {
        commit_runnable->wait_until_finished();
        commit_pending = false;
    }
}

RCSoundLayer::RCSoundLayer() : impl(std::make_shared<Impl>()) {}

std::shared_ptr<RCSound> RCSoundLayer::load_sound(engine::JobState* job, engine::FilePath const* path, RCSoundOption const* options, float volume,
                                                      float reference_distance, float rolloff_factor) {
    RCSoundOption const copied_options = *options;
    return impl->load_sound(job, path, &copied_options, volume, reference_distance, rolloff_factor);
}

std::shared_ptr<RCSound> RCSoundLayer::load_ambient_sound(engine::JobState* job, engine::FilePath const* path, RCSoundOption const* options, float volume,
                                                              float reference_distance, float rolloff_factor) {
    RCSoundOption copied_options = *options;
    return impl->load_ambient_sound(job, path, &copied_options, volume, reference_distance, rolloff_factor);
}

std::shared_ptr<RCSound> RCSoundLayer::load_streamed_sound(engine::JobState* job, engine::FilePath const* path) {
    return impl->load_streamed_sound(job, path);
}

std::unique_ptr<RCSoundLayer>& RCSoundLayer::owner() {
    static std::unique_ptr<RCSoundLayer> layer;
    return layer;
}

RCSoundLayer* RCSoundLayer::instance() {
    return owner().get();
}

void RCSoundLayer::Impl::mark_listener_environment_changed(std::vector<std::weak_ptr<RCAbstractSound>> const& references) {
    for (auto const& reference : references) {
        if (auto const sound = reference.lock()) {
            sound->mark_changed(SoundChange::listener_environment);
        }
    }
}

void RCSoundLayer::Impl::set_listener_environment(float strength, std::int32_t index) {
    if (environment_index == index && environment_strength == strength) {
        return;
    }
    environment_strength = strength;
    environment_index = index;
    environment_changed = true;
    mutex.lock();
    mark_listener_environment_changed(sounds);
    mark_listener_environment_changed(ambient_sounds);
    mutex.unlock();
}

void RCSoundLayer::Impl::erase_expired_references(std::vector<std::weak_ptr<RCAbstractSound>>& references) {
    auto index = references.size();
    while (index != 0) {
        --index;
        if (!references[index].expired()) {
            continue;
        }
        references.erase(references.begin() + static_cast<std::ptrdiff_t>(index));
    }
}

void RCSoundLayer::Impl::remove_expired_sounds() {
    mutex.lock();
    erase_expired_references(sounds);
    erase_expired_references(ambient_sounds);
    mutex.unlock();
}

engine::SoundLoadOption RCSoundLayer::Impl::sound_load_options(RCSoundOption options) {
    auto result = engine::SoundLoadOption{};
    if (has_flag(options, RCSoundOption::reserved_bit_2)) {
        result |= engine::SoundLoadOption::mono_to_stereo;
    }
    if (has_flag(options, RCSoundOption::music)) {
        result |= engine::SoundLoadOption::stereo_to_mono;
    }
    if (has_flag(options, RCSoundOption::verbose_loading)) {
        result |= engine::SoundLoadOption::debug;
    }
    return result;
}

double RCSoundLayer::Impl::play_handle_duration(engine::SoundPlayHandle* handle) {
    if (handle == nullptr) {
        return 0;
    }
    auto const* const handle_impl = static_cast<engine::SoundPlayHandleImpl const*>(handle);
    if (handle_impl->frequency == 0) {
        return 0;
    }
    return static_cast<double>(handle_impl->sample_count) / static_cast<double>(static_cast<std::uint32_t>(handle_impl->frequency));
}

float RCSoundLayer::rolloff_for_maximum_distance(float reference_distance, float maximum_distance) {
    if (maximum_distance > reference_distance) {
        return reference_distance / (maximum_distance - reference_distance);
    }
    return std::numeric_limits<float>::max();
}

std::shared_ptr<RCSound> RCSoundLayer::Impl::load_sound(engine::JobState* job, engine::FilePath const* path, RCSoundOption const* options, float volume,
                                                       float reference_distance, float rolloff_factor) {
    std::shared_ptr<RCSound> result;
    if (layer == nullptr) {
        return result;
    }
    engine::FilePath resolved;
    if (has_flag(options[0], RCSoundOption::search_extension)) {
        sound_path_with_extension(path, &resolved);
    } else {
        resolved.assign(*path);
    }
    auto loaded = layer->get_static_sound_from_file(*job, resolved, sound_load_options(options[0]));
    if (loaded.get() == nullptr) {
        return result;
    }
    RCSoundOption const copied_options = options[0];
    result = make_rc_sound(&copied_options, shared_from_this(), loaded.get(), nullptr, volume, reference_distance, rolloff_factor,
                           play_handle_duration(loaded.get()));
    mutex.lock();
    sounds.push_back(result);
    mutex.unlock();
    return result;
}

std::shared_ptr<RCSound> RCSoundLayer::Impl::load_streamed_sound(engine::JobState* job, engine::FilePath const* path) {
    std::shared_ptr<RCSound> result;
    if (layer == nullptr) {
        return result;
    }
    auto const sound_file = engine::get_sound_file(*job, *path, engine::SoundLoadOption{});
    if (sound_file.get() == nullptr) {
        return result;
    }
    engine::IntrusivePointer<engine::SoundFileAVStream> const stream{new engine::SoundFileAVStream(sound_file.get())};
    auto* const sound_layer = engine::SoundLayer::instance();
    auto const handle = sound_layer->create_stream_handle(stream.get());
    if (handle.get() == nullptr) {
        return result;
    }
    engine::SoundLayer* lock = nullptr;
    sound_layer->set_relative(lock, handle.get(), true);
    sound_layer->set_start_position_locked(lock, handle.get(), false);
    if (lock != nullptr) {
        lock->unlock();
    }
    RCSoundOption const options{};
    result = make_rc_sound(&options, shared_from_this(), handle.get(), nullptr, 1.0f, 1.0f, 1.0f, play_handle_duration(handle.get()));
    mutex.lock();
    sounds.push_back(result);
    mutex.unlock();
    return result;
}

std::shared_ptr<RCSound> RCSoundLayer::Impl::load_ambient_sound(engine::JobState* job, engine::FilePath const* path, RCSoundOption* options, float volume,
                                                               float reference_distance, float rolloff_factor) {
    std::shared_ptr<RCSound> result;
    std::shared_ptr<RCMultiambientSound> found;
    auto const requested_options = options[0];
    engine::FilePath resolved;
    if (has_flag(options[0], RCSoundOption::search_extension)) {
        sound_path_with_extension(path, &resolved);
    } else {
        resolved.assign(*path);
    }
    if (layer == nullptr) {
        return result;
    }
    auto const loaded_options = options[0];
    options[0] = loaded_options & ~RCSoundOption::verbose_loading;
    auto const verbose = has_flag(requested_options, RCSoundOption::verbose_loading);
    if (verbose) {
        engine::log_verbose("before getStaticSoundFromFile\n");
    }
    auto loaded = layer->get_static_sound_from_file(*job, resolved, sound_load_options(loaded_options));
    if (verbose) {
        engine::log_verbose("after getStaticSoundFromFile\n");
    }
    if (loaded.get() == nullptr) {
        return result;
    }
    mutex.lock();
    for (auto const& element : ambient_sounds) {
        auto const locked = element.lock();
        if (locked == nullptr) {
            continue;
        }
        auto candidate = std::static_pointer_cast<RCMultiambientSound>(locked);
        if (resolved.text == candidate->path.text && candidate->flags == options[0]) {
            found = std::move(candidate);
            break;
        }
    }
    if (found == nullptr) {
        RCSoundOption const copied_options = options[0];
        found = std::make_shared<RCMultiambientSound>(shared_from_this(), loaded.get(), &resolved, &copied_options);
        found->unlock_start_position();
        ambient_sounds.push_back(found);
    }
    if (found != nullptr) {
        RCSoundOption const copied_options = options[0];
        auto* const parent = found.get();
        result = make_rc_sound(&copied_options, shared_from_this(), nullptr, found, volume, reference_distance, rolloff_factor,
                               play_handle_duration(parent->play_handle.get()));
        auto* const child = result.get();
        if (!child->relative) {
            child->relative = true;
            child->mark_changed(SoundChange::relative);
        }
        child->unlock_start_position();
        auto* const parent_layer = parent->owner.get();
        parent_layer->mutex.lock();
        parent->children.push_back(result);
        parent_layer->mutex.unlock();
    }
    mutex.unlock();
    return result;
}

std::shared_ptr<RCSound> RCSoundLayer::load_sound_with_maximum_distance(engine::JobState* job, engine::FilePath const* path, RCSoundOption const* options,
                                                                            float volume, float reference_distance, float maximum_distance) {
    RCSoundOption const copied_options = options[0];
    auto const rolloff_factor = rolloff_for_maximum_distance(reference_distance, maximum_distance);
    return impl->load_sound(job, path, &copied_options, volume, reference_distance, rolloff_factor);
}

std::shared_ptr<RCSound> RCSoundLayer::load_ambient_sound_with_maximum_distance(engine::JobState* job, engine::FilePath const* path,
                                                                                    RCSoundOption const* options, float volume, float reference_distance,
                                                                                    float maximum_distance) {
    RCSoundOption copied_options = options[0];
    auto const rolloff_factor = rolloff_for_maximum_distance(reference_distance, maximum_distance);
    return impl->load_ambient_sound(job, path, &copied_options, volume, reference_distance, rolloff_factor);
}
}
