#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/flags.hpp"
#include "nolimits/application.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_menu_controller_input.hpp"
#include "nolimits/play.hpp"

#include <cstdint>

namespace nolimits::nativemethods::com::nolimitscoaster {
enum class VrConnectionFlag {
    vr_mode = 1u << 0,
    left_controller = 1u << 1,
    right_controller = 1u << 2,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::nativemethods::com::nolimitscoaster::VrConnectionFlag> = true;

namespace nolimits::nativemethods::com::nolimitscoaster {
void no_limits_get_version(VMState* state) {
    state->native_push_int(static_cast<std::int32_t>(version_number()));
}

void no_limits_get_vr_connection_state(VMState* state) {
    auto const* main = Main::instance();
    if (main == nullptr || main->head_mounted_main_menu == nullptr) {
        state->native_push_int(static_cast<std::int32_t>(VrConnectionFlag{}));
        return;
    }
    auto const flags = main_menu_holder_controller_input(main->head_mounted_main_menu.get())->pointer_flags;
    auto connection = has_pointer_flag(flags, PointerFlag::first_pointer) ? VrConnectionFlag::vr_mode | VrConnectionFlag::left_controller
                                                                           : VrConnectionFlag::vr_mode;
    connection = with_flag(connection, VrConnectionFlag::right_controller, has_pointer_flag(flags, PointerFlag::second_pointer));
    state->native_push_int(static_cast<std::int32_t>(connection));
}

void no_limits_get_editor(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<NoLimits>();
    engine::nlvm::ProtectedReference result;
    if (editor_instance != nullptr) {
        result = state->native_get_static_reference(&native.editor);
        if (result.handle == 0) {
            result = state->native_create_instance(&editor_class_name());
            state->native_set_static_reference(&native.editor, result);
        }
    }
    state->native_return_reference(result);
}

void no_limits_get_simulator(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<NoLimits>();
    engine::nlvm::ProtectedReference result;
    if (Play::instance() != nullptr) {
        result = state->native_get_static_reference(&native.simulator);
        if (result.handle == 0) {
            result = state->native_create_instance(&simulator_class_name());
            state->native_set_static_reference(&native.simulator, result);
        }
    }
    state->native_return_reference(result);
}
}
