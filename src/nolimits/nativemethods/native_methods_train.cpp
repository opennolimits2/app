#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/final_render_model_loading.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/streamed_sound_wrapper.hpp"
#include "nolimits/train.hpp"

#include <array>
#include <cstdint>

namespace nolimits::nativemethods::com::nolimitscoaster {

namespace {
struct TrainOfScript {
    NLCoaster* coaster = nullptr;
    std::int32_t index = 0;
};

TrainOfScript read_train(VMState* state, Train const& native, std::uint32_t handle) {
    auto const entity = state->native_get_int_field(handle, &native.coaster);
    auto const index = state->native_get_int_field(handle, &native.train_index);
    return {.coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)), .index = index};
}

std::array<std::uint32_t, 4> pop_orientation_handles(VMState* state) {
    auto const position = state->native_pop_reference();
    auto const side = state->native_pop_reference();
    auto const up = state->native_pop_reference();
    auto const direction = state->native_pop_reference();
    return {direction, up, side, position};
}
}

void train_get_bogie_count(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Train>();
    auto const train = read_train(state, native, state->native_pop_reference());
    std::int32_t count = 0;
    if (train.coaster != nullptr) {
        SimulationLock const lock;
        if (auto const* found = train.coaster->train_in(train.index); found != nullptr) {
            count = found->bogie_count;
        }
    }
    state->native_push_int(count);
    state->native_method = nullptr;
}

void train_get_bogie_matrix(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Train>();
    auto const matrix = state->native_pop_reference();
    auto const bogie_index = state->native_pop_int();
    auto const train = read_train(state, native, state->native_pop_reference());
    if (train.coaster != nullptr) {
        SimulationLock const lock;
        if (auto const* found = train.coaster->train_in(train.index); found != nullptr && found->has_bogie(bogie_index)) {
            native.matrix_fields.set_matrix(state, matrix, found->bogie(bogie_index)->frame);
        }
    }
    state->native_method = nullptr;
}

void train_get_bogie_orientation_and_position(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Train>();
    auto const handles = pop_orientation_handles(state);
    auto const bogie_index = state->native_pop_int();
    auto const train = read_train(state, native, state->native_pop_reference());
    if (train.coaster != nullptr) {
        engine::Matrix4x3rm<double> frame;
        auto found = false;
        {
            SimulationLock const lock;
            if (auto const* owner = train.coaster->train_in(train.index); owner != nullptr && owner->has_bogie(bogie_index)) {
                frame = owner->bogie(bogie_index)->frame;
                found = true;
            }
        }
        if (found) {
            native.store_orientation_and_position(state, handles, frame);
        }
    }
    state->native_method = nullptr;
}

void train_get_car_count(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Train>();
    auto const train = read_train(state, native, state->native_pop_reference());
    std::int32_t count = 0;
    if (train.coaster != nullptr) {
        SimulationLock const lock;
        if (auto const* found = train.coaster->train_in(train.index); found != nullptr) {
            count = static_cast<std::int32_t>(found->cars.size());
        }
    }
    state->native_push_int(count);
    state->native_method = nullptr;
}

void train_get_car_matrix(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Train>();
    auto const matrix = state->native_pop_reference();
    auto const car_index = state->native_pop_int();
    auto const train = read_train(state, native, state->native_pop_reference());
    if (train.coaster != nullptr) {
        SimulationLock const lock;
        if (auto const* found = train.coaster->train_in(train.index); found != nullptr && found->has_car(car_index)) {
            native.matrix_fields.set_matrix(state, matrix, found->car_at(car_index).frame);
        }
    }
    state->native_method = nullptr;
}

void train_get_car_orientation_and_position(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Train>();
    auto const handles = pop_orientation_handles(state);
    auto const car_index = state->native_pop_int();
    auto const train = read_train(state, native, state->native_pop_reference());
    if (train.coaster != nullptr) {
        engine::Matrix4x3rm<double> frame;
        auto found = false;
        {
            SimulationLock const lock;
            if (auto const* owner = train.coaster->train_in(train.index); owner != nullptr && owner->has_car(car_index)) {
                frame = owner->car_at(car_index).frame;
                found = true;
            }
        }
        if (found) {
            native.store_orientation_and_position(state, handles, frame);
        }
    }
    state->native_method = nullptr;
}

void train_get_speed(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Train>();
    auto const train = read_train(state, native, state->native_pop_reference());
    double speed = 0;
    if (train.coaster != nullptr) {
        SimulationLock const lock;
        if (auto const* found = train.coaster->train_in(train.index); found != nullptr) {
            speed = found->velocity;
        }
    }
    state->native_push_double(speed);
    state->native_method = nullptr;
}

void train_get_harness_state(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Train>();
    auto const train = read_train(state, native, state->native_pop_reference());
    float harness = 0;
    if (train.coaster != nullptr) {
        SimulationLock const lock;
        if (auto const* found = train.coaster->train_in(train.index); found != nullptr) {
            harness = found->harness_position;
        }
    }
    state->native_push_float(harness);
    state->native_method = nullptr;
}

void train_is_lashed_to_track(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Train>();
    auto const train = read_train(state, native, state->native_pop_reference());
    std::int32_t lashed = 0;
    if (train.coaster != nullptr) {
        SimulationLock const lock;
        if (auto const* found = train.coaster->train_in(train.index); found != nullptr) {
            lashed = found->lashed_to_track ? 1 : 0;
        }
    }
    state->native_push_int(lashed);
    state->native_method = nullptr;
}

void train_set_lashed_to_track(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Train>();
    auto const lashed = state->native_pop_int();
    auto const train = read_train(state, native, state->native_pop_reference());
    if (train.coaster != nullptr) {
        SimulationLock const lock;
        if (auto* found = train.coaster->train_in(train.index); found != nullptr) {
            found->control(lashed == 0 ? TrainControl::unlash_from_track : TrainControl::lash_to_track, 0);
        }
    }
    state->native_method = nullptr;
}

void train_get_onboard_streamed_sound(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<Train>();
    auto const self = state->native_get_this_reference();
    auto result = state->native_get_reference_field(self, &native.onboard_sound);
    auto const scripted = read_train(state, native, self.handle);
    if (scripted.coaster != nullptr) {
        SimulationLock const lock;
        if (auto* const train = scripted.coaster->train_in(scripted.index); train != nullptr) {
            auto* const sound = train->onboard_streamed_sound.get();
            auto unchanged = result.handle == 0 && sound == nullptr;
            if (result.handle != 0) {
                if (auto* const existing = state->native_find_native_object(&streamed_sound_native_type(), result.handle); existing != nullptr) {
                    auto const* const known = dynamic_cast<StreamedSoundWrapper*>(existing);
                    unchanged = known != nullptr && known == sound;
                }
            }
            if (!unchanged) {
                if (sound == nullptr) {
                    result.release();
                } else {
                    result = state->native_create_instance(&streamed_sound_class_name());
                    state->native_attach_native_object(&streamed_sound_native_type(), result.handle, sound);
                }
                state->native_set_reference_field(self.handle, &native.onboard_sound, result.handle);
            }
        }
    }
    state->native_return_reference(result);
}

void train_set_onboard_streamed_sound(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Train>();
    auto const sound_handle = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    auto const scripted = read_train(state, native, self);
    state->native_set_reference_field(self, &native.onboard_sound, sound_handle);
    if (scripted.coaster != nullptr) {
        SimulationLock const lock;
        if (auto* const train = scripted.coaster->train_in(scripted.index); train != nullptr) {
            if (sound_handle == 0) {
                train->set_onboard_streamed_sound(nullptr);
            } else if (auto* const object = state->native_find_native_object(&streamed_sound_native_type(), sound_handle); object != nullptr) {
                if (auto* const wrapper = dynamic_cast<StreamedSoundWrapper*>(object);
                    wrapper != nullptr) {
                    train->set_onboard_streamed_sound(wrapper);
                }
            }
        }
    }
    state->native_method = nullptr;
}
}
