#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/nativemethods/native_methods.hpp"

#include <cstdint>
#include <string>

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {

constexpr std::int32_t normal_mode_state_key = 0x2510;
constexpr std::int32_t no_scripted_state = -1;

struct BlockFields {
    std::uint32_t coaster = 0;
    std::uint32_t section = 0;
};

BlockFields read_block_fields(VMState* state, Block const& native, std::uint32_t handle) {
    auto const coaster = state->native_get_int_field(handle, &native.coaster);
    auto const section = state->native_get_int_field(handle, &native.section);
    return {.coaster = static_cast<std::uint32_t>(coaster), .section = static_cast<std::uint32_t>(section)};
}

LampState lamp_state_of_script_value(std::int32_t value) {
    auto const lamp_value = static_cast<std::uint32_t>(value);
    return lamp_value <= static_cast<std::uint32_t>(LampState::blinking) ? static_cast<LampState>(lamp_value) : LampState::off;
}

std::int32_t normal_mode_script_state(BlockState state) {
    switch (state) {
    case BlockState::no_block:
        return -3;
    case BlockState::offline:
        return 2;
    case BlockState::idle:
        return 0;
    case BlockState::approaching_forward:
        return 4;
    case BlockState::approaching_backward:
        return 5;
    case BlockState::full_manual_mode:
        return 6;
    case BlockState::station:
        return 3;
    default:
        return 1;
    }
}
}

void coaster_intern_native_block_or_section_node_is_section_with_section_id(VMState* state) {
    auto const section = state->native_pop_int();
    auto const entity = state->native_pop_int();
    std::int32_t is_section = 0;
    if (auto const* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
        SimulationLock const lock;
        if (coaster->block_system != nullptr) {
            is_section = coaster->block_system->section_by_identifier(static_cast<std::uint32_t>(section)) != nullptr ? 1 : 0;
        }
    }
    state->native_push_int(is_section);
}

void coaster_intern_native_block_or_section_node_is_block_with_section_id(VMState* state) {
    auto const section = state->native_pop_int();
    auto const entity = state->native_pop_int();
    std::int32_t is_block = 0;
    if (auto const* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
        SimulationLock const lock;
        if (auto const* node = coaster->block_node(static_cast<std::uint32_t>(section)); node != nullptr && node->section != nullptr) {
            is_block = node->has_block ? 1 : 0;
        }
    }
    state->native_push_int(is_block);
}

void block_get_number_of_trains_on_block(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const fields = read_block_fields(state, method->native_object<Block>(), state->native_pop_reference());
    std::int32_t count = 0;
    if (auto const* coaster = coaster_for_entity(state, fields.coaster); coaster != nullptr) {
        SimulationLock const lock;
        if (auto const* node = coaster->block_node(fields.section); node != nullptr) {
            count = node->train_count;
        }
    }
    state->native_push_int(count);
    state->native_method = nullptr;
}

void block_set_state(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const scripted_state = state->native_pop_int();
    auto const fields = read_block_fields(state, method->native_object<Block>(), state->native_pop_reference());
    if (auto const* coaster = coaster_for_entity(state, fields.coaster); coaster != nullptr) {
        SimulationLock const lock;
        if (coaster->operating_mode == OperatingMode::scripted) {
            if (auto* node = coaster->scripted_block_node(fields.section); node != nullptr) {
                node->set_scripted_state(scripted_state);
            }
        }
    }
    state->native_method = nullptr;
}

void block_get_state(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const fields = read_block_fields(state, method->native_object<Block>(), state->native_pop_reference());
    auto scripted_state = no_scripted_state;
    if (auto const* coaster = coaster_for_entity(state, fields.coaster); coaster != nullptr) {
        SimulationLock const lock;
        if (auto* node = coaster->scripted_block_node(fields.section); node != nullptr && coaster->operating_mode == OperatingMode::scripted) {
            scripted_state = node->scripted_state();
        }
    }
    state->native_push_int(scripted_state);
    state->native_method = nullptr;
}

void block_get_normal_mode_state(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const key = state->native_pop_int();
    auto const fields = read_block_fields(state, method->native_object<Block>(), state->native_pop_reference());
    auto normal_mode_state = -2;
    if (key == normal_mode_state_key) {
        normal_mode_state = -3;
        if (auto const* coaster = coaster_for_entity(state, fields.coaster); coaster != nullptr) {
            SimulationLock const lock;
            if (auto const* node = coaster->scripted_block_node(fields.section); node != nullptr) {
                normal_mode_state = coaster->operating_mode == OperatingMode::scripted ? no_scripted_state : normal_mode_script_state(node->state);
            }
        }
    }
    state->native_push_int(normal_mode_state);
    state->native_method = nullptr;
}

void section_intern_set_section_node_state(VMState* state) {
    auto const value = state->native_pop_int();
    auto const key = state->native_pop_int();
    auto const section = state->native_pop_int();
    auto const entity = state->native_pop_int();
    std::int32_t result = 0;
    if (auto* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
        SimulationLock const lock;
        if (coaster->block_system != nullptr) {
            result = coaster->block_system->set_section_node_state(static_cast<std::uint32_t>(section), static_cast<SectionNodeKey>(key), value);
        }
    }
    state->native_push_int(result);
}

void section_intern_get_section_node_state(VMState* state) {
    auto const fallback = state->native_pop_int();
    auto const key = state->native_pop_int();
    auto const section = state->native_pop_int();
    auto const entity = state->native_pop_int();
    auto result = fallback;
    if (auto* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
        SimulationLock const lock;
        if (coaster->block_system != nullptr) {
            SectionNodeValue value;
            value.real = 0;
            value.integer = fallback;
            coaster->block_system->section_node_state(static_cast<std::uint32_t>(section), static_cast<SectionNodeKey>(key), &value);
            result = value.integer;
        }
    }
    state->native_push_int(result);
}

void section_intern_get_section_node_state_double(VMState* state) {
    auto const fallback = state->native_pop_double();
    auto const key = state->native_pop_int();
    auto const section = state->native_pop_int();
    auto const entity = state->native_pop_int();
    auto result = fallback;
    if (auto* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
        SimulationLock const lock;
        if (coaster->block_system != nullptr) {
            SectionNodeValue value;
            value.integer = 0;
            value.real = fallback;
            coaster->block_system->section_node_state(static_cast<std::uint32_t>(section), static_cast<SectionNodeKey>(key), &value);
            result = value.real;
        }
    }
    state->native_push_double(result);
}

void block_intern_set_block_node_state(VMState* state) {
    auto const value = state->native_pop_int();
    auto const key = state->native_pop_int();
    auto const section = state->native_pop_int();
    auto const entity = state->native_pop_int();
    std::int32_t result = 0;
    if (auto const* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
        SimulationLock const lock;
        if (coaster->block_system != nullptr) {
            if (auto* node = coaster->block_system->block_of_section(static_cast<std::uint32_t>(section)); node != nullptr) {
                result = node->apply_control(key, value);
            }
        }
    }
    state->native_push_int(result);
}

void block_intern_get_block_node_state(VMState* state) {
    auto const key = state->native_pop_int();
    auto const section = state->native_pop_int();
    auto const entity = state->native_pop_int();
    std::int32_t value = 0;
    if (auto const* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
        SimulationLock const lock;
        if (coaster->block_system != nullptr) {
            if (auto* node = coaster->block_system->block_of_section(static_cast<std::uint32_t>(section)); node != nullptr) {
                node->state_value(key, &value);
            }
        }
    }
    state->native_push_int(value);
}

void block_register_state(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Block>();
    auto const lamp = lamp_state_of_script_value(state->native_pop_int());
    auto const name = state->native_pop_reference();
    auto const scripted_state = state->native_pop_int();
    auto const fields = read_block_fields(state, native, state->native_pop_reference());
    if (name == 0) {
        engine::nlvm::NativeContext const context{.state = state};
        engine::nlvm::throw_illegal_argument_exception(&context, "text string is null");
    }
    std::string text;
    state->native_get_utf8_string(name, &text);
    if (auto const* coaster = coaster_for_entity(state, fields.coaster); coaster != nullptr) {
        SimulationLock const lock;
        if (coaster->operating_mode == OperatingMode::scripted && coaster->block_system != nullptr) {
            if (auto* node = coaster->block_system->block_of_section(fields.section); node != nullptr && node->has_block) {
                node->register_scripted_state(scripted_state, text.c_str(), lamp);
            }
        }
    }
    state->native_method = nullptr;
}
}
