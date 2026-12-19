#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/allege.hpp"
#include "engine/benaphore.hpp"
#include "engine/benaphore_guard.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/entity.hpp"
#include "engine/log_function.hpp"
#include "engine/noise.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/vector.hpp"
#include "engine/video_stream.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/motion_profile.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/play.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rc_sound_wrapper_to_ref_object.hpp"
#include "nolimits/save_game_storage.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/streamed_sound_wrapper.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/weather.hpp"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
engine::SpinLock& weather_spin_lock() {
    static engine::SpinLock lock;
    return lock;
}

engine::SpinLock& day_sim_spin_lock() {
    static engine::SpinLock lock;
    return lock;
}

engine::Mutex& simulation_mutex() {
    static engine::Mutex mutex;
    return mutex;
}

void const* coaster_interface() {
    static std::byte identifier{};
    return &identifier;
}

void const* scene_object_interface() {
    static std::byte identifier{};
    return &identifier;
}

void const* track_trigger_interface() {
    static std::byte identifier{};
    return &identifier;
}

engine::IntrusivePointer<engine::RefObject> entity_for_id(std::uint32_t entity) {
    engine::BenaphoreGuard const guard{engine::entity_id_lock()};
    if (engine::entities_size <= entity) {
        return {};
    }
    return engine::IntrusivePointer<engine::RefObject>::retained(static_cast<engine::RefObject*>(engine::entities()[entity].get()));
}

engine::RefObject* resolve_native_object(engine::nlvm::VMState* state, std::uint32_t entity, void const* interface) {
    if (auto* cached = state->native_find_cached_object(entity, interface); cached != nullptr) {
        return cached;
    }
    auto const reference = entity_for_id(entity);
    if (reference == nullptr) {
        return nullptr;
    }
    auto* object = static_cast<engine::RefObject*>(
        const_cast<void*>(reference->query_interface(interface)));
    if (object != nullptr) {
        state->native_cache_object(entity, interface, object);
    }
    return object;
}

NLCoaster* coaster_for_entity(engine::nlvm::VMState* state, std::uint32_t entity) {
    return static_cast<NLCoaster*>(resolve_native_object(state, entity, coaster_interface()));
}
}

namespace nolimits::nativemethods::com::nolimitscoaster {
NLCoaster* coaster_of_this(VMState* state, RuntimeMethod const* method) {
    auto const& native = method->native_object<Coaster>();
    auto const handle = state->native_pop_reference();
    return coaster_for_entity(state, static_cast<std::uint32_t>(state->native_get_int_field(handle, &native.entity)));
}

namespace {
constexpr float HOURS_PER_DAY = 24;
constexpr float MINIMUM_PITCH = 0.1f;
constexpr std::uint32_t first_environment_mode = 18000000;
constexpr std::uint32_t ENVIRONMENT_MODE_COUNT = 4;
constexpr std::uint8_t unique_identifier_load_flag = 0x8;

RCSoundWrapperToRefObject* resolve_static_sound(VMState* state, std::uint32_t handle) {
    return static_cast<RCSoundWrapperToRefObject*>(state->native_find_native_object(&static_sound_native_type(), handle));
}

StreamedSoundWrapper* resolve_streamed_sound(VMState* state, std::uint32_t handle) {
    return static_cast<StreamedSoundWrapper*>(state->native_find_native_object(&streamed_sound_native_type(), handle));
}

WeatherManager* current_weather() {
    auto* play = Play::instance();
    if (play == nullptr) {
        return nullptr;
    }
    return play->park->weather.get();
}

template <auto field>
void push_weather_intensity(VMState* state) {
    state->native_discard_reference();
    auto* weather = current_weather();
    if (weather == nullptr) {
        state->native_push_float(0);
        return;
    }
    auto& lock = weather_spin_lock();
    lock.lock();
    auto const intensity = weather->*field;
    lock.unlock();
    state->native_push_float(intensity);
}

template <auto setter>
void set_weather_intensity(VMState* state) {
    auto const intensity = state->native_pop_float();
    state->native_discard_reference();
    auto* weather = current_weather();
    if (weather == nullptr) {
        return;
    }
    auto& lock = weather_spin_lock();
    lock.lock();
    (weather->*setter)(intensity);
    lock.unlock();
}
}

void simulator_get_cur_abs_simulation_time_sec(VMState* state) {
    state->native_discard_reference();
    state->native_push_double(engine::engine_time().current_time);
}

void simulator_get_cur_simulation_tick_sec(VMState* state) {
    state->native_discard_reference();
    auto const* time = &engine::engine_time();
    if (time->paused) {
        state->native_push_float(0);
        return;
    }
    if (time->in_sub_step) {
        state->native_push_float(time->step_duration);
        return;
    }
    state->native_push_float(static_cast<float>(time->frame_duration * static_cast<double>(time->time_factor)));
}

void simulator_get_cur_simulation_speed(VMState* state) {
    state->native_discard_reference();
    state->native_push_float(engine::engine_time().time_factor);
}

void simulator_get_cur_unscaled_tick_sec(VMState* state) {
    state->native_discard_reference();
    auto const* time = &engine::engine_time();
    if (time->paused) {
        state->native_push_float(0);
        return;
    }
    if (time->in_sub_step) {
        state->native_push_float(time->real_step_duration);
        return;
    }
    state->native_push_float(static_cast<float>(time->frame_duration));
}

void simulator_get_cur_wind_speed(VMState* state) {
    state->native_discard_reference();
    auto* weather = current_weather();
    if (weather == nullptr) {
        state->native_push_float(0);
        return;
    }
    auto& lock = weather_spin_lock();
    lock.lock();
    auto const speed = weather->current_wind_speed();
    lock.unlock();
    state->native_push_float(speed);
}

void simulator_get_cur_wind_azimuth(VMState* state) {
    state->native_discard_reference();
    auto* weather = current_weather();
    if (weather == nullptr) {
        state->native_push_float(0);
        return;
    }
    auto& lock = weather_spin_lock();
    lock.lock();
    auto const azimuth = weather->wind_azimuth;
    lock.unlock();
    state->native_push_float(static_cast<float>(engine::radians(static_cast<double>(azimuth))));
}

void simulator_get_cur_sun_azimuth(VMState* state) {
    state->native_discard_reference();
    auto* play = Play::instance();
    if (play == nullptr || play->park->sun == nullptr) {
        state->native_push_float(0);
        return;
    }
    state->native_push_float(play->park->sun->azimuth);
}

void simulator_get_cur_sun_elevation(VMState* state) {
    state->native_discard_reference();
    auto* play = Play::instance();
    if (play == nullptr) {
        state->native_push_float(0);
        return;
    }
    state->native_push_float(play->park->sun_elevation());
}

void simulator_get_cur_time_of_day(VMState* state) {
    state->native_discard_reference();
    auto* play = Play::instance();
    if (play == nullptr) {
        state->native_push_float(0);
        return;
    }
    auto& lock = day_sim_spin_lock();
    lock.lock();
    auto const* day_sim = play->park->day_sim.get();
    auto const hours = day_sim == nullptr ? 0.0f : day_sim->time_of_day;
    lock.unlock();
    state->native_push_float(hours);
}

void simulator_set_cur_time_of_day(VMState* state) {
    auto const fraction = state->native_pop_float() / HOURS_PER_DAY;
    auto const hours = fraction > 0 ? std::fmin(fraction, 1.0f) * HOURS_PER_DAY : 0.0f;
    auto* play = Play::instance();
    if (play == nullptr) {
        return;
    }
    auto& lock = day_sim_spin_lock();
    lock.lock();
    if (auto* day_sim = play->park->day_sim.get(); day_sim != nullptr) {
        day_sim->set_time_of_day(hours);
    }
    lock.unlock();
}

void simulator_is_paused(VMState* state) {
    state->native_discard_reference();
    state->native_push_int(engine::engine_time().paused ? 1 : 0);
}

void simulator_set_rain_intensity(VMState* state) {
    set_weather_intensity<&WeatherManager::set_rain_intensity>(state);
}

void simulator_get_rain_intensity(VMState* state) {
    push_weather_intensity<&WeatherManager::rain_intensity>(state);
}

void simulator_set_snow_intensity(VMState* state) {
    set_weather_intensity<&WeatherManager::set_snow_intensity>(state);
}

void simulator_get_snow_intensity(VMState* state) {
    push_weather_intensity<&WeatherManager::snow_intensity>(state);
}

void simulator_set_fog_intensity(VMState* state) {
    set_weather_intensity<&WeatherManager::set_fog_intensity>(state);
}

void simulator_get_fog_intensity(VMState* state) {
    push_weather_intensity<&WeatherManager::fog_intensity>(state);
}

void simulator_set_wind_intensity(VMState* state) {
    set_weather_intensity<&WeatherManager::set_wind_intensity>(state);
}

void simulator_get_wind_intensity(VMState* state) {
    push_weather_intensity<&WeatherManager::wind_intensity>(state);
}

void simulator_set_overcast_intensity(VMState* state) {
    set_weather_intensity<&WeatherManager::set_overcast_intensity>(state);
}

void simulator_get_overcast_intensity(VMState* state) {
    push_weather_intensity<&WeatherManager::overcast_intensity>(state);
}

void simulator_set_cloud_intensity(VMState* state) {
    set_weather_intensity<&WeatherManager::set_cloud_intensity>(state);
}

void simulator_get_cloud_intensity(VMState* state) {
    push_weather_intensity<&WeatherManager::cloud_intensity>(state);
}

void simulator_set_thunder_intensity(VMState* state) {
    set_weather_intensity<&WeatherManager::set_thunder_intensity>(state);
}

void simulator_get_thunder_intensity(VMState* state) {
    push_weather_intensity<&WeatherManager::thunder_intensity>(state);
}

void simulator_get_coaster_count(VMState* state) {
    state->native_discard_reference();
    auto* play = Play::instance();
    if (play == nullptr) {
        state->native_push_int(0);
        return;
    }
    state->native_push_int(static_cast<std::int32_t>(play->park->coasters.size()));
}

void simulator_intern_get_coaster_at(VMState* state) {
    auto const index = state->native_pop_int();
    state->native_discard_reference();
    auto* play = Play::instance();
    if (play == nullptr || index < 0) {
        state->native_push_int(0);
        return;
    }
    auto const& coasters = play->park->coasters;
    auto const size = coasters.size();
    if (index >= static_cast<std::int32_t>(size)) {
        state->native_push_int(0);
        return;
    }
    auto const position = std::size_t{static_cast<std::uint32_t>(index)};
    ASSERT_VECTOR_INDEX(position, size);
    state->native_push_int(coasters[position]->entity_id);
}

void simulator_intern_get_scene_object_entity_ids_for_unique_identifier(VMState* state) {
    auto const identifier = state->native_get_reference_argument(0);
    engine::nlvm::ProtectedReference result;
    std::vector<std::int32_t> ids;
    if (identifier.handle != 0) {
        std::string name;
        state->native_get_utf8_string(identifier.handle, &name);
        if (!name.empty()) {
            if (auto* const play = Play::instance(); play != nullptr) {
                auto const& instances = play->park->scene_object_instances;
                for (auto const& instance : instances) {
                    auto const* const scene_object = instance->scene_object.get();
                    if ((scene_object->load_flags & unique_identifier_load_flag) != 0 && scene_object->data.unique_identifier == name) {
                        ids.emplace_back(instance->entity_id);
                    }
                }
            }
            if (ids.size() > std::size_t{INT32_MAX - 1}) {
                ids.resize(INT32_MAX - 1);
            }
        }
        result = state->native_create_int_array(static_cast<std::int32_t>(ids.size()), ids.data());
    }
    state->native_return_reference(result);
}

std::string Simulator::game_state_identifier(engine::nlvm::NativeContext const& context, std::uint32_t handle) {
    std::string identifier;
    if (handle == 0) {
        return identifier;
    }
    context.state->native_get_utf8_string(handle, &identifier);
    if (identifier.empty()) {
        return identifier;
    }
    if (!SaveGameStorage::is_uuid(identifier)) {
        engine::nlvm::throw_illegal_argument_exception(&context, "id must be UUID string or null");
    }
    engine::to_lower(identifier);
    return identifier;
}

void simulator_delete_game_state(VMState* state) {
    engine::nlvm::NativeContext const context{.state = state};
    auto const identifier = Simulator::game_state_identifier(context, state->native_pop_reference());
    SaveGameStorage::instance()->remove(identifier);
}

void simulator_save_game_state(VMState* state) {
    engine::nlvm::NativeContext const context{.state = state};
    auto const bytes = state->native_pop_reference();
    auto const identifier_handle = state->native_pop_reference();
    state->native_discard_reference();
    auto const identifier = Simulator::game_state_identifier(context, identifier_handle);
    auto const lock = state->native_lock_object(bytes);
    auto const size = static_cast<std::size_t>(std::bit_cast<std::int32_t>(lock.words[engine::nlvm::ARRAY_LENGTH_WORD]));
    auto const* const data = reinterpret_cast<std::uint8_t const*>(engine::nlvm::array_elements(lock.words));
    SaveGameStorage::instance()->save(identifier, size, data);
}

void simulator_load_game_state(VMState* state) {
    engine::nlvm::NativeContext const context{.state = state};
    engine::nlvm::ProtectedReference result;
    auto const identifier_handle = state->native_get_reference_argument(1);
    std::vector<std::uint8_t> bytes;
    auto const identifier = Simulator::game_state_identifier(context, identifier_handle.handle);
    if (SaveGameStorage::instance()->load(identifier, &bytes) && bytes.size() <= std::size_t{INT32_MAX - 1}) {
        result = state->native_create_byte_array(static_cast<std::int32_t>(bytes.size()), bytes.data());
    }
    state->native_return_reference(result);
}

void simulator_get_terrain_height(VMState* state) {
    auto const z = state->native_pop_float();
    auto const x = state->native_pop_float();
    state->native_discard_reference();
    auto* play = Play::instance();
    if (play == nullptr || play->park->terrain == nullptr) {
        state->native_push_float(0);
        return;
    }
    engine::Vector3<float> point{.x = x, .y = 0, .z = z};
    engine::Vector3<float> normal;
    play->park->terrain->height_and_normal_at(point, normal, false);
    state->native_push_float(point.y);
}

void coaster_intern_native_get_coaster_style_id(VMState* state) {
    auto* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(state->native_pop_int()));
    std::int32_t style = 0;
    if (coaster != nullptr) {
        SimulationLock const lock;
        style = static_cast<std::int32_t>(coaster->style->style_id);
    }
    state->native_push_int(style);
}

void coaster_intern_get_train_count(VMState* state) {
    auto* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(state->native_pop_int()));
    std::int32_t count = 0;
    if (coaster != nullptr) {
        SimulationLock const lock;
        count = static_cast<std::int32_t>(coaster->trains.size());
    }
    state->native_push_int(count);
}

void coaster_is_emergency_stop(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto* coaster = coaster_of_this(state, method);
    std::int32_t stopped = 0;
    if (coaster != nullptr) {
        SimulationLock const lock;
        stopped = coaster->emergency_stop ? 1 : 0;
    }
    state->native_push_int(stopped);
    state->native_method = nullptr;
}

void coaster_get_block_system_mode(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto* coaster = coaster_of_this(state, method);
    std::int32_t mode = -1;
    if (coaster != nullptr) {
        SimulationLock const lock;
        if (coaster->running) {
            auto const index = static_cast<std::uint32_t>(static_cast<std::uint8_t>(coaster->block_mode)) - 1;
            mode = index < 3 ? static_cast<std::int32_t>(index & 0xff) : -1;
        }
    }
    state->native_push_int(mode);
    state->native_method = nullptr;
}

void coaster_is_scripted_operation_mode(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto* coaster = coaster_of_this(state, method);
    std::int32_t scripted = 0;
    if (coaster != nullptr) {
        SimulationLock const lock;
        scripted = coaster->operating_mode == OperatingMode::scripted ? 1 : 0;
    }
    state->native_push_int(scripted);
    state->native_method = nullptr;
}

void coaster_can_change_emergency_stop(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto* coaster = coaster_of_this(state, method);
    std::int32_t possible = 0;
    if (coaster != nullptr) {
        SimulationLock const lock;
        possible = coaster->can_release_emergency_stop(nullptr) ? 1 : 0;
    }
    state->native_push_int(possible);
    state->native_method = nullptr;
}

void static_sound_get_length(VMState* state) {
    auto* peer = resolve_static_sound(state, state->native_pop_reference());
    state->native_push_double(peer == nullptr ? 0.0 : peer->sound->duration);
}

void static_sound_play(VMState* state) {
    if (auto* peer = resolve_static_sound(state, state->native_pop_reference()); peer != nullptr) {
        peer->sound->start_immediately();
    }
}

void static_sound_play_loop(VMState* state) {
    auto* peer = resolve_static_sound(state, state->native_pop_reference());
    if (peer == nullptr) {
        return;
    }
    auto* sound = peer->sound.get();
    if (sound->state == SoundState::stopped) {
        sound->restart = true;
    }
    sound->state = SoundState::fading_in;
    sound->fade_rate = 0;
    sound->gain = sound->volume;
    sound->target_gain = sound->volume;
}

void static_sound_stop(VMState* state) {
    if (auto* peer = resolve_static_sound(state, state->native_pop_reference()); peer != nullptr) {
        peer->sound->stop_immediately();
    }
}

void static_sound_stop_faded(VMState* state) {
    auto const fade_time = state->native_pop_float();
    if (auto* peer = resolve_static_sound(state, state->native_pop_reference()); peer != nullptr) {
        peer->sound->stop(fade_time);
    }
}

void static_sound_set_ambient_mode(VMState* state) {
    auto const ambient = state->native_pop_int() != 0;
    auto* peer = resolve_static_sound(state, state->native_pop_reference());
    if (peer == nullptr) {
        return;
    }
    auto* sound = peer->sound.get();
    if (sound->relative == ambient) {
        return;
    }
    sound->relative = ambient;
    sound->mark_changed(SoundChange::relative);
}

void static_sound_set_gain(VMState* state) {
    auto const gain = state->native_pop_float();
    if (auto* peer = resolve_static_sound(state, state->native_pop_reference()); peer != nullptr) {
        peer->sound->set_volume(gain);
    }
}

void static_sound_set_gain_faded(VMState* state) {
    auto const fade_time = state->native_pop_float();
    auto const gain = state->native_pop_float();
    if (auto* peer = resolve_static_sound(state, state->native_pop_reference()); peer != nullptr) {
        peer->sound->fade_volume(gain, fade_time);
    }
}

void static_sound_set_pitch(VMState* state) {
    auto const pitch = state->native_pop_float();
    auto* peer = resolve_static_sound(state, state->native_pop_reference());
    if (peer == nullptr) {
        return;
    }
    auto* sound = peer->sound.get();
    sound->set_pitch(pitch > MINIMUM_PITCH ? std::fmin(pitch, 10.0f) : MINIMUM_PITCH);
}

void static_sound_set_doppler_mode(VMState* state) {
    auto const doppler = state->native_pop_int() != 0;
    if (auto* peer = resolve_static_sound(state, state->native_pop_reference()); peer != nullptr) {
        peer->sound->set_start_position_locked(doppler);
    }
}

void static_sound_set_distance_parameters(VMState* state) {
    auto const rolloff_factor = state->native_pop_float();
    auto const reference_distance = state->native_pop_float();
    if (auto* peer = resolve_static_sound(state, state->native_pop_reference()); peer != nullptr) {
        peer->sound->set_distance_attenuation(reference_distance, rolloff_factor);
    }
}

void static_sound_set_environment_mode(VMState* state) {
    engine::nlvm::NativeContext const context{.state = state};
    auto const value = state->native_pop_int();
    auto* peer = resolve_static_sound(state, state->native_pop_reference());
    if (peer == nullptr) {
        return;
    }
    auto* sound = peer->sound.get();
    auto const mode = static_cast<std::uint32_t>(value) - first_environment_mode;
    if (mode >= ENVIRONMENT_MODE_COUNT) {
        engine::log_at_level(engine::LogLevel::error)("StaticSound.setEnvironmentMode: invalid parameter\n");
        if (legacy_park_first_threshold() == 0) {
            engine::nlvm::throw_illegal_argument_exception(&context, "invalid parameter");
        }
        return;
    }
    auto const environment_mode = static_cast<EnvironmentMode>(mode);
    if (sound->environment_mode == environment_mode) {
        return;
    }
    sound->environment_mode = environment_mode;
    sound->mark_changed(SoundChange::environment_mode);
}

void streamed_sound_play(VMState* state) {
    if (auto* wrapper = resolve_streamed_sound(state, state->native_pop_reference()); wrapper != nullptr) {
        wrapper->start_immediately();
    }
}

void streamed_sound_play_loop(VMState* state) {
    if (auto* wrapper = resolve_streamed_sound(state, state->native_pop_reference()); wrapper != nullptr) {
        wrapper->play();
    }
}

void streamed_sound_stop(VMState* state) {
    if (auto* wrapper = resolve_streamed_sound(state, state->native_pop_reference()); wrapper != nullptr) {
        wrapper->stop_immediately();
    }
}

void streamed_sound_stop_faded(VMState* state) {
    auto const fade_time = state->native_pop_float();
    if (auto* wrapper = resolve_streamed_sound(state, state->native_pop_reference()); wrapper != nullptr) {
        wrapper->stop(fade_time);
    }
}

void streamed_sound_set_gain(VMState* state) {
    auto const gain = state->native_pop_float();
    if (auto* wrapper = resolve_streamed_sound(state, state->native_pop_reference()); wrapper != nullptr) {
        wrapper->set_gain(gain);
    }
}

void streamed_sound_set_gain_faded(VMState* state) {
    auto const fade_time = state->native_pop_float();
    auto const gain = state->native_pop_float();
    if (auto* wrapper = resolve_streamed_sound(state, state->native_pop_reference()); wrapper != nullptr) {
        wrapper->fade_gain(gain, fade_time);
    }
}

template <auto interface>
void push_is_entity(VMState* state) {
    auto const entity = state->native_pop_int();
    std::int32_t matches = 0;
    if (entity != 0) {
        matches = resolve_native_object(state, static_cast<std::uint32_t>(entity), interface()) != nullptr ? 1 : 0;
    }
    state->native_push_int(matches);
}

void simulator_intern_is_coaster(VMState* state) {
    push_is_entity<&coaster_interface>(state);
}

void simulator_intern_is_sco(VMState* state) {
    push_is_entity<&scene_object_interface>(state);
}

void simulator_intern_is_track_trigger(VMState* state) {
    push_is_entity<&track_trigger_interface>(state);
}

void track_trigger_intern_get_coaster_event_count(VMState* state) {
    auto* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(state->native_pop_int()));
    std::int32_t count = 0;
    if (coaster != nullptr) {
        SimulationLock const lock;
        count = static_cast<std::int32_t>(coaster->events.size());
    }
    state->native_push_int(count);
}

void track_trigger_intern_get_coaster_event(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<TrackTrigger>();
    auto const message = state->native_pop_reference();
    auto const index = state->native_pop_int();
    auto* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(state->native_pop_int()));
    std::int32_t found = 0;
    if (coaster != nullptr) {
        SimulationLock const lock;
        auto const size = coaster->events.size();
        if (index >= 0 && index < static_cast<std::int32_t>(size)) {
            auto const position = std::size_t{static_cast<std::uint32_t>(index)};
            ASSERT_VECTOR_INDEX(position, size);
            auto const& event = coaster->events[position];
            state->native_set_int_field(message, &native.message_type, static_cast<std::int32_t>(event.type));
            if (event.type == CoasterEventType::trigger_entered || event.type == CoasterEventType::trigger_left) {
                state->native_set_int_field(message, &native.message_source, static_cast<engine::Entity const*>(event.source)->entity_id);
                state->native_set_int_field(message, &native.message_train, event.train->index);
            }
            found = 1;
        }
    }
    state->native_push_int(found);
    state->native_method = nullptr;
}

void tools_cubic_ramp(VMState* state) {
    auto const factor = state->native_pop_double();
    if (factor <= 0) {
        state->native_push_double(0);
        return;
    }
    if (factor >= 1) {
        state->native_push_double(1);
        return;
    }
    auto const square = factor * factor;
    auto const shape = factor * -2.0 + 3.0;
    state->native_push_double(square * shape);
}

void tools_quintic_ramp(VMState* state) {
    auto const factor = state->native_pop_double();
    if (factor <= 0) {
        state->native_push_double(0);
        return;
    }
    if (factor >= 1) {
        state->native_push_double(1);
        return;
    }
    auto const square = factor * factor;
    auto const cube = factor * square;
    auto const inner = factor * 6.0 + -15.0;
    auto const shape = factor * inner + 10.0;
    state->native_push_double(cube * shape);
}

void tools_lerp_float(VMState* state) {
    auto const to = state->native_pop_float();
    auto const from = state->native_pop_float();
    auto const factor = state->native_pop_float();
    state->native_push_float((1.0f - factor) * from + to * factor);
}

void tools_lerp_double(VMState* state) {
    auto const to = state->native_pop_double();
    auto const from = state->native_pop_double();
    auto const factor = state->native_pop_double();
    state->native_push_double((1.0 - factor) * from + to * factor);
}

void tools_perlin_noise(VMState* state) {
    auto const z = state->native_pop_float();
    auto const y = state->native_pop_float();
    auto const x = state->native_pop_float();
    state->native_push_float(engine::perlin_noise_3d(x, y, z));
}

template <auto profile>
void push_switch_ramp(VMState* state) {
    engine::nlvm::NativeContext const context{.state = state};
    auto const time = state->native_pop_double();
    auto const ramp_time = state->native_pop_double();
    auto const distance = state->native_pop_double();
    auto const duration = state->native_pop_double();
    auto const position = profile(duration, distance, ramp_time, time);
    if (std::isnan(position)) {
        engine::nlvm::throw_native_error(&context, "invalid arguments");
    }
    state->native_push_double(position);
}

void tools_switch_ramp_c1(VMState* state) {
    push_switch_ramp<&acceleration_limited_position>(state);
}

void tools_switch_ramp_c2(VMState* state) {
    push_switch_ramp<&jerk_limited_position>(state);
}

void static_sound_set_position(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<StaticSound>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (vector != 0) {
        if (auto* peer = resolve_static_sound(state, self); peer != nullptr) {
            auto const position = state->object_field<engine::Vector3<float>>(vector, native.vector3f_fields.x.word);
            peer->sound->move_sound_to(position);
        }
    }
    state->native_method = nullptr;
}

void static_sound_set_position_components(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const z = state->native_pop_float();
    auto const y = state->native_pop_float();
    auto const x = state->native_pop_float();
    if (auto* peer = resolve_static_sound(state, state->native_pop_reference()); peer != nullptr) {
        peer->sound->move_sound_to({.x = x, .y = y, .z = z});
    }
    state->native_method = nullptr;
}

void streamed_sound_get_streaming_position(VMState* state) {
    double position = 0.0;
    if (auto* sound = resolve_streamed_sound(state, state->native_pop_reference()); sound != nullptr) {
        position = sound->playback_position();
    }
    state->native_push_double(position);
}

void streamed_video_set_audio_gain(VMState* state) {
    auto const gain = state->native_pop_float();
    if (auto* stream = state->native_find_native_object(&streamed_video_native_type(), state->native_pop_reference()); stream != nullptr) {
        (static_cast<engine::VideoStream*>(stream))->set_audio_gain(gain);
    }
}

void streamed_video_get_streaming_position(VMState* state) {
    double position = 0.0;
    if (auto* stream = state->native_find_native_object(&streamed_video_native_type(), state->native_pop_reference()); stream != nullptr) {
        position = (static_cast<engine::VideoStream*>(stream))->playback_position();
    }
    state->native_push_double(position);
}

void streamed_video_play(VMState* state) {
    if (auto* stream = state->native_find_native_object(&streamed_video_native_type(), state->native_pop_reference()); stream != nullptr) {
        (static_cast<engine::VideoStream*>(stream))->play(false);
    }
}

void streamed_video_play_loop(VMState* state) {
    if (auto* stream = state->native_find_native_object(&streamed_video_native_type(), state->native_pop_reference()); stream != nullptr) {
        (static_cast<engine::VideoStream*>(stream))->play(true);
    }
}

void streamed_video_stop(VMState* state) {
    if (auto* stream = state->native_find_native_object(&streamed_video_native_type(), state->native_pop_reference()); stream != nullptr) {
        (static_cast<engine::VideoStream*>(stream))->stop();
    }
}
}
