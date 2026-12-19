#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/spin_lock.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_command.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace nolimits {
engine::SpinLock& external_ride_camera_lock() {
    static engine::SpinLock lock;
    return lock;
}
}

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {
using engine::nlvm::array_elements_word;
constexpr std::int32_t maximum_button_help_command = 999;
constexpr std::array BUTTON_HELP_COMMANDS = {
    PlayCommand::fly_forward, PlayCommand::fly_backward, PlayCommand::fly_left,   PlayCommand::fly_right,        PlayCommand::fly_up,
    PlayCommand::fly_down,    PlayCommand::action,       PlayCommand::next_train, PlayCommand::next_car,         PlayCommand::next_seat,
    PlayCommand::change_view_mode, PlayCommand::fly_faster, PlayCommand::fly_slower, PlayCommand::custom_0,       PlayCommand::custom_1,
    PlayCommand::custom_2,    PlayCommand::custom_3,     PlayCommand::custom_4,   PlayCommand::custom_5,         PlayCommand::custom_6,
    PlayCommand::custom_7,    PlayCommand::custom_8,     PlayCommand::custom_9,
};

struct ExternalRideCameraGuard {
    engine::SpinLock& lock;

    ExternalRideCameraGuard() : lock(external_ride_camera_lock()) {
        lock.lock();
    }

    ~ExternalRideCameraGuard() {
        lock.unlock();
    }

    ExternalRideCameraGuard(ExternalRideCameraGuard const&) = delete;
    ExternalRideCameraGuard& operator=(ExternalRideCameraGuard const&) = delete;
};

float propagating_maximum_with_zero(float value) {
    if (std::isnan(value)) {
        return value + 0.0f;
    }
    return value > 0.0f ? value : 0.0f;
}
}

void external_ride_view_set_camera_matrix(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const matrix = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (matrix != 0) {
        auto const elements = state->object_words(matrix)[native.matrix_fields.elements.word];
        auto converted = engine::nlvm::load_value<engine::Matrix4x4<float>>(state->checked_object_words(elements) + array_elements_word);
        sanitize_external_camera_matrix(converted);
        if (auto* const camera = native.resolve_camera(state, self); camera != nullptr) {
            ExternalRideCameraGuard const guard;
            camera->set_matrix(converted);
        }
    }
    state->native_method = nullptr;
}

void external_ride_view_set_enter_warp_point(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    engine::nlvm::NativeContext const context{.state = state};
    auto const& native = method->native_object<ExternalRideView>();
    auto const radius = state->native_pop_float();
    auto const position = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (position == 0) {
        engine::nlvm::throw_illegal_argument_exception(&context, "pos is null");
    }
    auto const components = state->object_field<engine::Vector3<float>>(position, native.vector3f_fields.x.word);
    if (auto* const camera = native.resolve_camera(state, self); camera != nullptr) {
        auto const limited = propagating_maximum_with_zero(radius);
        ExternalRideCameraGuard const guard;
        camera->enter_warp_position = components;
        camera->enter_warp_radius = limited;
    }
    state->native_method = nullptr;
}

void external_ride_view_set_label(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    engine::nlvm::NativeContext const context{.state = state};
    auto const& native = method->native_object<ExternalRideView>();
    auto const label = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (label == 0) {
        engine::nlvm::throw_illegal_argument_exception(&context, "label is null");
    }
    std::string text;
    state->native_get_utf8_string(label, &text);
    if (auto* const camera = native.resolve_camera(state, self); camera != nullptr) {
        ExternalRideCameraGuard const guard;
        camera->label = text;
    }
    state->native_method = nullptr;
}

void external_ride_view_deactivate(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto* const camera = native.resolve_camera(state, state->native_pop_reference());
    if (camera != nullptr) {
        ExternalRideCameraGuard const guard;
        camera->view_transition_pending = true;
    }
    state->native_method = nullptr;
}

void external_ride_view_is_active(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto* const camera = native.resolve_camera(state, state->native_pop_reference());
    std::int32_t active = 0;
    if (camera != nullptr) {
        ExternalRideCameraGuard const guard;
        active = camera->view_active;
    }
    state->native_push_int(active);
    state->native_method = nullptr;
}

void external_ride_view_is_in_walk_mode(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto* const camera = native.resolve_camera(state, state->native_pop_reference());
    std::int32_t in_walk_mode = 0;
    if (camera != nullptr) {
        ExternalRideCameraGuard const guard;
        if (!camera->view_active) {
            if (auto const* views = play_views_instance(); views != nullptr) {
                in_walk_mode = views->is_walk_view() ? 1 : 0;
            }
        } else {
            in_walk_mode = camera->walk_mode ? 1 : 0;
        }
    }
    state->native_push_int(in_walk_mode);
    state->native_method = nullptr;
}

void external_ride_view_set_enter_warp_point_auto_activate(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const enabled = state->native_pop_int();
    if (auto* const camera = native.resolve_camera(state, state->native_pop_reference()); camera != nullptr) {
        ExternalRideCameraGuard const guard;
        camera->enter_warp_point_auto_activate = enabled != 0;
    }
    state->native_method = nullptr;
}

void external_ride_view_set_enter_warp_point_enabled(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const enabled = state->native_pop_int();
    if (auto* const camera = native.resolve_camera(state, state->native_pop_reference()); camera != nullptr) {
        ExternalRideCameraGuard const guard;
        camera->enter_warp_point_enabled = enabled != 0;
    }
    state->native_method = nullptr;
}

void external_ride_view_set_clamp_angles_enabled(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const enabled = state->native_pop_int();
    if (auto* const camera = native.resolve_camera(state, state->native_pop_reference()); camera != nullptr) {
        ExternalRideCameraGuard const guard;
        camera->clamp_angles_enabled = enabled != 0;
    }
    state->native_method = nullptr;
}

void external_ride_view_set_morphing_enabled(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const enabled = state->native_pop_int();
    if (auto* const camera = native.resolve_camera(state, state->native_pop_reference()); camera != nullptr) {
        ExternalRideCameraGuard const guard;
        camera->morphing_enabled = enabled != 0;
    }
    state->native_method = nullptr;
}

void external_ride_view_get_current_car_index(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const count = state->native_pop_int();
    auto const self = state->native_pop_reference();
    if (count < 1) {
        state->native_push_int(-1);
        state->native_method = nullptr;
        return;
    }
    std::int32_t index = -1;
    if (auto* const camera = native.resolve_camera(state, self); camera != nullptr) {
        ExternalRideCameraGuard const guard;
        index = camera->car_index;
    }
    state->native_push_int(index % count);
    state->native_method = nullptr;
}

void external_ride_view_set_current_car_index(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const index = state->native_pop_int();
    if (auto* const camera = native.resolve_camera(state, state->native_pop_reference()); camera != nullptr) {
        ExternalRideCameraGuard const guard;
        camera->car_index = index > 0 ? index : 0;
    }
    state->native_method = nullptr;
}

void external_ride_view_get_current_seat_index(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const count = state->native_pop_int();
    auto const self = state->native_pop_reference();
    if (count < 1) {
        state->native_push_int(-1);
        state->native_method = nullptr;
        return;
    }
    std::int32_t index = -1;
    if (auto* const camera = native.resolve_camera(state, self); camera != nullptr) {
        ExternalRideCameraGuard const guard;
        index = camera->seat_index;
    }
    state->native_push_int(index % count);
    state->native_method = nullptr;
}

void external_ride_view_set_current_seat_index(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const index = state->native_pop_int();
    if (auto* const camera = native.resolve_camera(state, state->native_pop_reference()); camera != nullptr) {
        ExternalRideCameraGuard const guard;
        camera->seat_index = index > 0 ? index : 0;
    }
    state->native_method = nullptr;
}

void external_ride_view_set_exit_view_absolute(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const absolute = state->native_pop_int();
    if (auto* const camera = native.resolve_camera(state, state->native_pop_reference()); camera != nullptr) {
        ExternalRideCameraGuard const guard;
        camera->exit_view_absolute = absolute != 0;
    }
    state->native_method = nullptr;
}

void external_ride_view_set_exit_view_enabled(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const enabled = state->native_pop_int();
    if (auto* const camera = native.resolve_camera(state, state->native_pop_reference()); camera != nullptr) {
        ExternalRideCameraGuard const guard;
        camera->exit_view_enabled = enabled != 0;
    }
    state->native_method = nullptr;
}

void external_ride_view_set_exit_view_position(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (vector != 0) {
        auto const components = state->object_field<engine::Vector3<float>>(vector, native.vector3f_fields.x.word);
        if (auto* const camera = native.resolve_camera(state, self); camera != nullptr) {
            ExternalRideCameraGuard const guard;
            camera->exit_view_position = components;
        }
    }
    state->native_method = nullptr;
}

void external_ride_view_set_exit_view_look_direction(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (vector != 0) {
        auto const components = state->object_field<engine::Vector3<float>>(vector, native.vector3f_fields.x.word);
        if (auto* const camera = native.resolve_camera(state, self); camera != nullptr) {
            ExternalRideCameraGuard const guard;
            camera->exit_view_look_direction = components;
        }
    }
    state->native_method = nullptr;
}

void external_ride_view_set_button_help_description(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<ExternalRideView>();
    auto const text_handle = state->native_pop_reference();
    auto const command = state->native_pop_int();
    auto const self = state->native_pop_reference();
    std::string text;
    if (text_handle != 0) {
        state->native_get_utf8_string(text_handle, &text);
    }
    auto const index = static_cast<std::uint32_t>(command - 1);
    if (command <= maximum_button_help_command && index < BUTTON_HELP_COMMANDS.size()) {
        if (auto* const camera = native.resolve_camera(state, self); camera != nullptr) {
            ExternalRideCameraGuard const guard;
            camera->set_button_help(BUTTON_HELP_COMMANDS[index], text);
        }
    }
    state->native_method = nullptr;
}
}
