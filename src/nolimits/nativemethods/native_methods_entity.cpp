#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/engine.hpp"
#include "engine/entity.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/play.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/settings_command.hpp"
#include "nolimits/settings_command_list.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {
constexpr std::int32_t maximum_button = 999;
constexpr std::uint32_t BUTTON_COUNT = 23;
constexpr std::array<std::uint8_t, BUTTON_COUNT> BUTTON_COMMANDS = {7, 8, 9, 10, 11, 12, 42, 27, 28, 29, 26, 13, 14, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52};
constexpr std::size_t MAXIMUM_ARRAY_LENGTH = 0x7ffffffe;
}

void button_is_pressed(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const button = state->native_pop_int();
    std::int32_t pressed = 0;
    if (button <= maximum_button && static_cast<std::uint32_t>(button - 1) < BUTTON_COUNT) {
        if (auto const* play = Play::instance(); play != nullptr) {
            if (auto const* command_state = play->command_state(BUTTON_COMMANDS[static_cast<std::uint32_t>(button - 1)]);
                command_state != nullptr && (command_state->held || command_state->triggered)) {
                pressed = !(command_state->value < 0.4f) ? 1 : 0;
            }
        }
    }
    state->native_push_int(pressed);
    state->native_method = nullptr;
}

void button_get_assigned_key_string(VMState* state) {
    std::string key_text;
    auto const button = state->native_get_int_argument(0);
    if (button <= maximum_button && static_cast<std::uint32_t>(button - 1) < BUTTON_COUNT) {
        auto const identifier = BUTTON_COMMANDS[static_cast<std::uint32_t>(button - 1)];
        if (auto const* command = mutable_settings()->command_list.find_command(identifier); command != nullptr) {
            command->input_text(key_text, true);
        }
    }
    auto const result = state->native_create_string_from_utf8(key_text);
    state->native_return_reference(result);
}

void entity_get_entity_id_for_name(VMState* state) {
    std::string name;
    auto const handle = state->native_pop_reference();
    state->native_get_utf8_string(handle, &name);
    state->native_push_int(static_cast<std::int32_t>(engine::entity_id_for_name(name)));
}

void entity_get_entity_ids_for_name(VMState* state) {
    std::string name;
    std::vector<std::uint32_t> identifiers;
    auto const argument = state->native_get_reference_argument(0);
    engine::nlvm::ProtectedReference result;
    state->native_get_utf8_string(argument.handle, &name);
    engine::entity_ids_for_name(name.c_str(), identifiers);
    if (!identifiers.empty()) {
        auto const count = std::min(identifiers.size(), MAXIMUM_ARRAY_LENGTH);
        std::vector<std::int32_t> const values(identifiers.begin(), identifiers.begin() + static_cast<std::ptrdiff_t>(count));
        result = state->native_create_int_array(static_cast<std::int32_t>(count), values.data());
    }
    state->native_return_reference(result);
}

void entity_get_entity_name_for_id(VMState* state) {
    auto const identifier = static_cast<std::uint32_t>(state->native_get_int_argument(0));
    auto* const entity = engine::entity_at_identifier(identifier);
    if (entity == nullptr) {
        state->native_return_null();
        return;
    }
    std::string name;
    entity->name(&name);
    auto const reference = state->native_create_string_from_utf8(name);
    state->native_return_reference(reference);
}
}
