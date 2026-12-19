#include "engine/nlvm/native_field_resolution.hpp"
#include "engine/nlvm/string_constant.hpp"
#include "engine/nlvm/utf8_constant.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/string_w.hpp"
#include "engine/v_string_w.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <tuple>

namespace engine::nlvm {

std::uint32_t* push_string_constant(VMState* state, RuntimeConstant const* constant, std::uint32_t* top) {
    auto handle = std::get<ValueConstant>(*constant).value[0];
    if (handle == 0) {
        state->stack_top = top;
        auto const index = static_cast<std::uint16_t>(constant - state->constant_pool);
        auto const* const owner = state->method->owner;
        auto const& entries = owner->constant_pool.entries;
        auto const count = entries.size();
        if (count <= index) {
            throw_runtime_exception(state, nullptr, "InternalError: ldc: invalid string index");
        }
        auto const* const string_constant = entries[index].get();
        if (string_constant == nullptr || string_constant->tag != ConstantPoolTag::string) {
            throw_runtime_exception(state, nullptr, "InternalError: ldc: invalid string index");
        }
        auto const text_index = static_cast<StringConstant const*>(string_constant)->utf8_index;
        if (count <= text_index) {
            throw_runtime_exception(state, nullptr, "InternalError: ldc: invalid string index");
        }
        auto const* const text_constant = entries[text_index].get();
        if (text_constant == nullptr || text_constant->tag != ConstantPoolTag::utf8) {
            throw_runtime_exception(state, nullptr, "InternalError: ldc: invalid string index");
        }
        handle = state->intern_string_constant(state->instruction_pointer, static_cast<Utf8Constant const*>(text_constant)->wide_text);
        std::get<ValueConstant>(*const_cast<RuntimeConstant*>(constant)).value[0] = handle;
    }
    *state->type_slot(top + 1) = StackSlotType::reference;
    ++top;
    *top = handle;
    return top;
}

std::uint64_t take_garbage_collection_milliseconds() {
    auto& microseconds = garbage_collection_microseconds();
    auto const total = microseconds.load(std::memory_order_acquire);
    auto const milliseconds = total / 1000;
    if (total >= 1000) {
        microseconds.fetch_add(0 - milliseconds * 1000, std::memory_order_acq_rel);
    }
    return milliseconds;
}
}
