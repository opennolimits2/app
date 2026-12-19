#include "engine/nlvm/vm_state.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/native_field_resolution.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/object_lock.hpp"
#include "engine/nlvm/protected_reference.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_array_class.hpp"
#include "engine/nlvm/vm_built_in_type_array_class.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_memory.hpp"
#include "engine/nlvm/vm_opcode.hpp"
#include "engine/nlvm/vm_reference_type_array_class.hpp"
#include "engine/scalar_math.hpp"
#include "engine/v_string_w.hpp"
#include "engine/wide_string.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::nlvm {

namespace {
constexpr std::uint8_t wide_load_int = 0x15;
constexpr std::uint8_t wide_load_long = 0x16;
constexpr std::uint8_t wide_load_float = 0x17;
constexpr std::uint8_t wide_load_double = 0x18;
constexpr std::uint8_t wide_load_reference = 0x19;
constexpr std::uint8_t wide_store_int = 0x36;
constexpr std::uint8_t wide_store_long = 0x37;
constexpr std::uint8_t wide_store_float = 0x38;
constexpr std::uint8_t wide_store_double = 0x39;
constexpr std::uint8_t wide_store_reference = 0x3a;

struct SwitchPair {
    std::int32_t key = 0;
    std::int32_t offset = 0;
};

}

StackSlotType* VMState::type_slot(std::uint32_t* slot) const {
    return type_stack_base + (slot - stack_base);
}

std::uint32_t* VMState::object_words(std::uint32_t handle) const {
    return objects[handle];
}

void VMState::native_discard_reference() {
    *type_slot(stack_top) = StackSlotType::value;
    --stack_top;
}

std::int32_t VMState::native_pop_int() {
    auto const value = std::bit_cast<std::int32_t>(*stack_top);
    --stack_top;
    return value;
}

float VMState::native_pop_float() {
    auto const value = std::bit_cast<float>(*stack_top);
    --stack_top;
    return value;
}

double VMState::native_pop_double() {
    auto const value = load_value<double>(stack_top - 1);
    stack_top -= 2;
    return value;
}

std::int64_t VMState::native_pop_long() {
    auto const value = load_value<std::int64_t>(stack_top - 1);
    stack_top -= 2;
    return value;
}

std::uint32_t VMState::native_pop_reference() {
    *type_slot(stack_top) = StackSlotType::value;
    auto const handle = *stack_top;
    --stack_top;
    return handle;
}

ProtectedReference VMState::protected_reference(std::uint32_t handle) const {
    ProtectedReference reference;
    reference.handle = handle;
    if (handle != 0) {
        virtual_machine->protect_ref(handle);
        reference.virtual_machine = virtual_machine;
    }
    return reference;
}

ProtectedReference VMState::native_pop_protected_reference() {
    return protected_reference(native_pop_reference());
}

ProtectedReference VMState::native_get_reference_argument(std::uint32_t index) const {
    return protected_reference(frame[index]);
}

ProtectedReference VMState::native_get_this_reference() const {
    return protected_reference(frame[0]);
}

ProtectedReference VMState::native_get_reference_field(ProtectedReference const& object, NativeField const* field) const {
    return protected_reference(checked_object_words(object.handle)[field->word]);
}

void VMState::native_push_reference(ProtectedReference const& reference) {
    auto const handle = reference.handle;
    *type_slot(stack_top + 1) = StackSlotType::reference;
    ++stack_top;
    *stack_top = handle;
}

void VMState::native_push_float(float value) {
    ++stack_top;
    *stack_top = std::bit_cast<std::uint32_t>(value);
}

void VMState::native_push_int(std::int32_t value) {
    ++stack_top;
    *stack_top = std::bit_cast<std::uint32_t>(value);
}

void VMState::native_push_double(double value) {
    store_value(stack_top + 1, value);
    stack_top += 2;
}

void VMState::native_push_long(std::int64_t value) {
    store_value(stack_top + 1, value);
    stack_top += 2;
}

VMClass* VMState::native_class(std::uint32_t handle) const {
    return load_value<VMClass*>(object_words(handle));
}

bool VMState::native_declaring_class_name(std::uint32_t handle, MethodReference const* reference, std::string* name) const {
    name->clear();
    if (handle == 0) {
        return false;
    }
    auto const* const vm_class = load_value<VMClass const*>(objects[handle]);
    if (vm_class == nullptr) {
        return false;
    }
    auto const* method = vm_class->find_method(reference);
    if (method == nullptr) {
        return false;
    }
    if (vm_class->virtual_methods.size() <= method->virtual_index) {
        return false;
    }
    auto const* owner = vm_class->virtual_methods[method->virtual_index]->owner;
    if (owner == nullptr) {
        return false;
    }
    name->assign(owner->name);
    return true;
}

std::int32_t VMState::native_get_int_argument(std::uint32_t index) const {
    return std::bit_cast<std::int32_t>(frame[index]);
}

bool VMState::native_get_bool_argument(std::uint32_t index) const {
    return frame[index] != 0;
}

float VMState::native_get_float_argument(std::uint32_t index) const {
    return std::bit_cast<float>(frame[index]);
}

double VMState::native_get_double_argument(std::uint32_t index) const {
    auto const low = std::uint64_t{frame[index]};
    auto const high = std::uint64_t{frame[index + 1]};
    return std::bit_cast<double>(low | high << 32);
}

std::int64_t VMState::native_get_long_argument(std::uint32_t index) const {
    auto const low = std::uint64_t{frame[index]};
    auto const high = std::uint64_t{frame[index + 1]};
    return std::bit_cast<std::int64_t>(low | high << 32);
}

RefObject* VMState::native_find_native_object(std::uint32_t const* type, std::uint32_t handle) const {
    return virtual_machine->find_native_object(type, handle);
}

IntrusivePointer<RefObject> VMState::native_acquire_native_object(std::uint32_t const* type, std::uint32_t handle) const {
    return IntrusivePointer<RefObject>::retained(virtual_machine->find_native_object(type, handle));
}

void VMState::native_attach_native_object(std::uint32_t const* type, std::uint32_t handle, RefObject* object) {
    virtual_machine->set_native_object(type, handle, object);
}

std::uint32_t* VMState::checked_object_words(std::uint32_t handle) const {
    if (handle == 0) {
        throw_null_pointer_exception(instruction_pointer);
    }
    return objects[handle];
}

float VMState::native_get_float_field(std::uint32_t handle, NativeField const* field) const {
    return std::bit_cast<float>(checked_object_words(handle)[field->word]);
}

void VMState::native_get_int_fields(std::uint32_t handle, std::int32_t count, NativeField const* fields, std::int32_t* values) const {
    auto const* words = checked_object_words(handle);
    for (std::int32_t index = 0; index < count; ++index) {
        values[index] = std::bit_cast<std::int32_t>(words[fields[index].word]);
    }
}

void VMState::native_set_float_fields(std::uint32_t handle, std::int32_t count, NativeField const* fields, float const* values) {
    auto* words = checked_object_words(handle);
    for (std::int32_t index = 0; index < count; ++index) {
        words[fields[index].word] = std::bit_cast<std::uint32_t>(values[index]);
    }
}

void VMState::native_set_int_field(std::uint32_t handle, NativeField const* field, std::int32_t value) {
    checked_object_words(handle)[field->word] = std::bit_cast<std::uint32_t>(value);
}

std::int32_t VMState::native_get_int_field(std::uint32_t handle, NativeField const* field) const {
    return std::bit_cast<std::int32_t>(checked_object_words(handle)[field->word]);
}

void VMState::native_set_bool_field(std::uint32_t handle, NativeField const* field, std::int32_t value) {
    checked_object_words(handle)[field->word] = std::bit_cast<std::uint32_t>(value);
}

void VMState::native_set_reference_field(std::uint32_t handle, NativeField const* field, std::uint32_t value) {
    checked_object_words(handle)[field->word] = value;
}

double VMState::native_get_double_field(std::uint32_t handle, NativeField const* field) const {
    return load_value<double>(checked_object_words(handle) + field->word);
}

void VMState::native_set_double_field(std::uint32_t handle, NativeField const* field, double value) {
    store_value(checked_object_words(handle) + field->word, value);
}

std::uint32_t const* VMState::native_array_words(std::uint32_t handle) const {
    return checked_object_words(handle);
}

void VMState::clear_frame_types(std::ptrdiff_t words) {
    if (words != 0) {
        std::fill_n(type_frame, words, StackSlotType::value);
    }
}

void VMState::restore_caller_frame() {
    auto const caller = frames.back();
    frames.pop_back();
    instruction_pointer = caller.instruction_pointer;
    auto const offset = std::size_t{caller.frame_offset};
    frame = stack_base + offset;
    type_frame = type_stack_base + offset;
    method = caller.method;
    constant_pool = caller.method->constant_pool;
}

std::uint32_t* VMState::leave_native_frame() {
    auto* const returned = frame;
    clear_frame_types(stack_top - (returned - 1));
    restore_caller_frame();
    return returned;
}

std::uint32_t* VMState::return_word(std::uint32_t* top) {
    auto const value = *top;
    auto* const returned = frame;
    clear_frame_types(top - returned);
    restore_caller_frame();
    *returned = value;
    return returned;
}

std::uint32_t* VMState::return_wide(std::uint32_t* top) {
    auto const value = load_value<std::uint64_t>(top - 1);
    auto* const returned = frame;
    clear_frame_types((top - 2) - (returned - 1));
    restore_caller_frame();
    store_value(returned, value);
    return returned + 1;
}

std::uint32_t* VMState::return_int(std::uint32_t* top) {
    return return_word(top);
}

std::uint32_t* VMState::return_float(std::uint32_t* top) {
    return return_word(top);
}

std::uint32_t* VMState::return_long(std::uint32_t* top) {
    return return_wide(top);
}

std::uint32_t* VMState::return_double(std::uint32_t* top) {
    return return_wide(top);
}

std::uint32_t* VMState::return_reference(std::uint32_t* top) {
    *type_slot(top) = StackSlotType::value;
    auto const value = *top;
    auto* const returned = frame;
    clear_frame_types(top - returned);
    restore_caller_frame();
    *type_slot(returned) = StackSlotType::reference;
    *returned = value;
    return returned;
}

std::uint32_t* VMState::return_void(std::uint32_t* top) {
    auto* const returned = frame - 1;
    clear_frame_types(top - returned);
    restore_caller_frame();
    return returned;
}

std::uint8_t const* VMState::lookup_switch_target(std::uint8_t const* instruction, std::int32_t key) const {
    auto const* operands = instruction + 1;
    operands += (std::uint32_t{0} - static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(operands))) & 3;
    auto const default_offset = load_value<std::int32_t>(operands);
    auto const* const pairs = operands + 2 * sizeof(std::int32_t);
    std::uint32_t first = 0;
    auto last = load_value<std::uint32_t>(operands + sizeof(std::int32_t));
    while (last > first) {
        auto const middle = first + (last - first) / 2;
        auto const pair = load_value<SwitchPair>(pairs + std::size_t{middle} * sizeof(SwitchPair));
        if (pair.key == key) {
            return instruction + pair.offset;
        }
        if (pair.key > key) {
            last = middle;
        } else {
            first = middle + 1;
        }
    }
    return instruction + default_offset;
}

std::uint32_t* VMState::load_wide_array_element(std::uint8_t const* instruction, std::uint32_t* top) const {
    auto const index = *top;
    auto* const slot = top - 1;
    *type_slot(slot) = StackSlotType::value;
    auto const array = *slot;
    if (array == 0) {
        throw_null_pointer_exception(instruction);
    }
    auto const* words = object_words(array);
    if (index >= words[ARRAY_LENGTH_WORD]) {
        throw_array_index_out_of_bounds_exception(instruction);
    }
    store_value(slot, load_value<std::uint64_t>(words + array_elements_word + std::size_t{index} * 2));
    return top;
}

std::uint32_t* VMState::store_wide_array_element(std::uint8_t const* instruction, std::uint32_t* top) const {
    auto const value = load_value<std::uint64_t>(top - 1);
    auto const index = top[-2];
    auto* const slot = top - 3;
    *type_slot(slot) = StackSlotType::value;
    auto const array = *slot;
    if (array == 0) {
        throw_null_pointer_exception(instruction);
    }
    auto* words = object_words(array);
    if (index >= words[ARRAY_LENGTH_WORD]) {
        throw_array_index_out_of_bounds_exception(instruction);
    }
    store_value(words + array_elements_word + std::size_t{index} * 2, value);
    return top - 4;
}

std::uint8_t const* VMState::execute_wide(std::uint8_t const* instruction, std::uint32_t* top) {
    auto const variable = load_value<std::uint16_t>(instruction + 1);
    auto const opcode = *instruction;
    switch (opcode) {
    case wide_load_int:
    case wide_load_float:
        top[1] = frame[variable];
        stack_top = top + 1;
        return instruction + 3;
    case wide_load_long:
    case wide_load_double:
        store_value(top + 1, load_value<std::uint64_t>(frame + variable));
        stack_top = top + 2;
        return instruction + 3;
    case wide_load_reference: {
        auto const value = frame[variable];
        *type_slot(top + 1) = StackSlotType::reference;
        top[1] = value;
        stack_top = top + 1;
        return instruction + 3;
    }
    case wide_store_int:
    case wide_store_float:
        type_frame[variable] = StackSlotType::value;
        frame[variable] = *top;
        stack_top = top - 1;
        return instruction + 3;
    case wide_store_long:
    case wide_store_double:
        type_frame[variable] = StackSlotType::value;
        type_frame[variable + 1] = StackSlotType::value;
        store_value(frame + variable, load_value<std::uint64_t>(top - 1));
        stack_top = top - 2;
        return instruction + 3;
    case wide_store_reference:
        type_frame[variable] = StackSlotType::reference;
        *type_slot(top) = StackSlotType::value;
        frame[variable] = *top;
        stack_top = top - 1;
        return instruction + 3;
    default:
        break;
    }
    if (opcode >= wide_load_int && opcode <= wide_store_reference) {
        std::abort();
    }
    stack_top = top;
    auto const increment = load_value<std::int16_t>(instruction + 3);
    frame[variable] = frame[variable] + static_cast<std::uint32_t>(std::int32_t{increment});
    return instruction + 5;
}

void VMState::native_return_int(std::int32_t value) {
    auto* const returned = leave_native_frame();
    *returned = std::bit_cast<std::uint32_t>(value);
    stack_top = returned;
}

void VMState::native_return_reference(ProtectedReference const& reference) {
    auto const handle = reference.handle;
    auto* const returned = leave_native_frame();
    *type_slot(returned) = StackSlotType::reference;
    *returned = handle;
    stack_top = returned;
}

void VMState::native_return_null() {
    auto* const returned = leave_native_frame();
    *type_slot(returned) = StackSlotType::reference;
    *returned = 0;
    stack_top = returned;
}

void VMState::native_return_void() {
    auto* const returned = leave_native_frame();
    stack_top = returned - 1;
}

RefObject* VMState::native_find_cached_object(std::uint32_t entity, void const* type) const {
    auto const found = cached_objects.find({entity, type});
    if (found == cached_objects.end()) {
        return nullptr;
    }
    return found->second.get();
}

TypedSlot VMState::take_typed_slot() {
    auto* slot = stack_top;
    auto* type = type_slot(slot);
    auto const kind = *type;
    *type = StackSlotType::value;
    auto const value = *slot;
    stack_top = slot - 1;
    return {.type = kind, .value = value};
}

void VMState::place_typed_slot(std::uint32_t* slot, TypedSlot typed) {
    *type_slot(slot) = typed.type;
    *slot = typed.value;
}

std::uint32_t* VMState::duplicate_top_below_second(std::uint32_t* top) {
    stack_top = top;
    auto const first = take_typed_slot();
    auto const second = take_typed_slot();
    auto* const base = stack_top + 1;
    place_typed_slot(base, first);
    place_typed_slot(base + 1, second);
    place_typed_slot(base + 2, first);
    return base + 2;
}

std::uint32_t* VMState::duplicate_top_below_third(std::uint32_t* top) {
    stack_top = top;
    auto const first = take_typed_slot();
    auto const second = take_typed_slot();
    auto const third = take_typed_slot();
    auto* const base = stack_top + 1;
    place_typed_slot(base, first);
    place_typed_slot(base + 1, third);
    place_typed_slot(base + 2, second);
    place_typed_slot(base + 3, first);
    return base + 3;
}

std::uint32_t* VMState::duplicate_pair_below_third(std::uint32_t* top) {
    stack_top = top;
    auto const first = take_typed_slot();
    auto const second = take_typed_slot();
    auto const third = take_typed_slot();
    auto* const base = stack_top + 1;
    place_typed_slot(base, second);
    place_typed_slot(base + 1, first);
    place_typed_slot(base + 2, third);
    place_typed_slot(base + 3, second);
    place_typed_slot(base + 4, first);
    return base + 4;
}

std::uint32_t* VMState::duplicate_pair_below_fourth(std::uint32_t* top) {
    stack_top = top;
    auto const first = take_typed_slot();
    auto const second = take_typed_slot();
    auto const third = take_typed_slot();
    auto const fourth = take_typed_slot();
    auto* const base = stack_top + 1;
    place_typed_slot(base, second);
    place_typed_slot(base + 1, first);
    place_typed_slot(base + 2, fourth);
    place_typed_slot(base + 3, third);
    place_typed_slot(base + 4, second);
    place_typed_slot(base + 5, first);
    return base + 5;
}

StaticFieldConstant const& VMState::static_field_constant(std::uint8_t const* operands) const {
    return constant<StaticFieldConstant>(load_value<std::uint16_t>(operands));
}

std::uint8_t const* VMState::get_static_field(std::uint8_t* operands, std::uint32_t* top) {
    auto const& constant = static_field_constant(operands);
    auto const* resume = operands + 2;
    if (!constant.owner->static_initialized) {
        return initialize_static_class(resume, top, constant.owner);
    }
    auto const* storage = constant.storage;
    switch (constant.type) {
    case FieldType::integer:
        top[1] = *storage;
        stack_top = top + 1;
        operands[-1] = 0xd9;
        return resume;
    case FieldType::float_value:
        top[1] = *storage;
        stack_top = top + 1;
        operands[-1] = 0xd7;
        return resume;
    case FieldType::reference: {
        auto const value = *storage;
        *type_slot(top + 1) = StackSlotType::reference;
        top[1] = value;
        stack_top = top + 1;
        operands[-1] = 0xdd;
        return resume;
    }
    case FieldType::double_value:
        store_value(top + 1, load_value<std::uint64_t>(storage));
        stack_top = top + 2;
        operands[-1] = 0xdb;
        return resume;
    case FieldType::long_value:
        store_value(top + 1, load_value<std::uint64_t>(storage));
        stack_top = top + 2;
        return resume;
    default:
        std::abort();
    }
}

std::uint8_t const* VMState::put_static_field(std::uint8_t* operands, std::uint32_t* top) {
    auto const& constant = static_field_constant(operands);
    auto const* resume = operands + 2;
    if (!constant.owner->static_initialized) {
        return initialize_static_class(resume, top, constant.owner);
    }
    auto* storage = constant.storage;
    switch (constant.type) {
    case FieldType::integer:
        *storage = *top;
        stack_top = top - 1;
        operands[-1] = 0xda;
        return resume;
    case FieldType::float_value:
        *storage = *top;
        stack_top = top - 1;
        operands[-1] = 0xd8;
        return resume;
    case FieldType::reference:
        *type_slot(top) = StackSlotType::value;
        *storage = *top;
        stack_top = top - 1;
        operands[-1] = 0xde;
        return resume;
    case FieldType::double_value:
        store_value(storage, load_value<std::uint64_t>(top - 1));
        stack_top = top - 2;
        operands[-1] = 0xdc;
        return resume;
    case FieldType::long_value:
        store_value(storage, load_value<std::uint64_t>(top - 1));
        stack_top = top - 2;
        return resume;
    default:
        std::abort();
    }
}

std::uint32_t* push_float_constant(VMState*, RuntimeConstant const* constant, std::uint32_t* top) {
    ++top;
    *top = std::get<ValueConstant>(*constant).value[0];
    return top;
}

std::uint32_t* push_int_constant(VMState*, RuntimeConstant const* constant, std::uint32_t* top) {
    ++top;
    *top = std::get<ValueConstant>(*constant).value[0];
    return top;
}

std::uint32_t* push_two_word_constant(VMState*, RuntimeConstant const* constant, std::uint32_t* top) {
    auto const& value = std::get<ValueConstant>(*constant).value;
    store_value(top + 1, value);
    return top + 2;
}
}

namespace engine::nlvm {
std::uint32_t VMState::native_get_checked_reference_in_array(ObjectLock const* lock, std::int32_t index) {
    auto* const array_class = load_value<VMClass*>(lock->words);
    if (array_class->as_reference_type_array_class() == nullptr) {
        throw_runtime_exception_at_current_instruction(this, "InternalError: native_getCheckedArrayLengthForArray: not a reference array");
    }
    if (index < 0 || std::bit_cast<std::int32_t>(lock->words[ARRAY_LENGTH_WORD]) <= index) {
        throw_runtime_exception_at_current_instruction(this, array_index_out_of_bounds_exception_name());
    }
    return lock->words[array_elements_word + static_cast<std::uint32_t>(index)];
}

float VMState::native_get_checked_float_in_array(ObjectLock const* lock, std::int32_t index) {
    auto* const array_class = load_value<VMClass*>(lock->words);
    auto const* const primitive_class = array_class->as_built_in_type_array_class();
    if (primitive_class == nullptr || primitive_class->element_type != PrimitiveArrayElementType::float_value) {
        throw_runtime_exception_at_current_instruction(this, "InternalError: native_getCheckedFloatInArrayAtIndex: not a float array");
    }
    if (index < 0 || std::bit_cast<std::int32_t>(lock->words[ARRAY_LENGTH_WORD]) <= index) {
        throw_runtime_exception_at_current_instruction(this, array_index_out_of_bounds_exception_name());
    }
    return std::bit_cast<float>(lock->words[array_elements_word + static_cast<std::uint32_t>(index)]);
}

void VMState::native_set_checked_float_in_array(ObjectLock const* lock, std::int32_t index, float value) {
    auto* const array_class = load_value<VMClass*>(lock->words);
    auto const* const primitive_class = array_class->as_built_in_type_array_class();
    if (primitive_class == nullptr || primitive_class->element_type != PrimitiveArrayElementType::float_value) {
        throw_runtime_exception_at_current_instruction(this, "InternalError: native_setCheckedFloatInArrayAtIndex: not a float array");
    }
    if (index < 0 || std::bit_cast<std::int32_t>(lock->words[ARRAY_LENGTH_WORD]) <= index) {
        throw_runtime_exception_at_current_instruction(this, array_index_out_of_bounds_exception_name());
    }
    lock->words[array_elements_word + static_cast<std::uint32_t>(index)] = std::bit_cast<std::uint32_t>(value);
}

void VMState::set_first_mode_blocked(bool blocked) {
    if ((first_mode_blocked != 0) == blocked) {
        return;
    }
    if (virtual_machine != nullptr) {
        std::atomic_ref{virtual_machine->first_mode_count}.fetch_add(blocked ? 1 : -1, std::memory_order_acq_rel);
    }
    first_mode_blocked = blocked;
}

void VMState::set_virtual_machine(VirtualMachine* machine) {
    auto* const current = virtual_machine;
    if (current != machine) {
        if (current != nullptr) {
            auto& primary = second_mode_blocked == 0 ? current->third_mode_count : current->second_mode_count;
            std::atomic_ref{primary}.fetch_sub(1, std::memory_order_acq_rel);
            if (first_mode_blocked != 0) {
                std::atomic_ref{virtual_machine->second_mode_count}.fetch_sub(1, std::memory_order_acq_rel);
            }
        }
        if (machine != nullptr) {
            auto& primary = second_mode_blocked == 0 ? machine->third_mode_count : machine->second_mode_count;
            std::atomic_ref{primary}.fetch_add(1, std::memory_order_acq_rel);
            if (first_mode_blocked != 0) {
                std::atomic_ref{machine->first_mode_count}.fetch_add(1, std::memory_order_acq_rel);
            }
        }
        virtual_machine = machine;
    }
    if (machine == nullptr) {
        objects = nullptr;
        objects_end = nullptr;
        return;
    }
    objects = machine->objects.data();
    objects_end = objects + machine->objects.size();
}

namespace {
constexpr std::uint32_t static_method_flag = 0x8;
}

std::uint8_t const* VMState::run_pending_initializer(std::uint8_t const* resume, VMClass* owner) {
    auto const* const instruction = resume - 3;
    auto const* const initializer = owner->pending_static_initializer(this);
    if (initializer == nullptr) {
        ASSERT(owner->static_initialized);
        return instruction;
    }
    instruction_pointer = instruction;
    auto const frame_offset = static_cast<std::uint32_t>(static_cast<std::uint64_t>(frame - stack_base));
    push_call_frame(instruction, frame_offset);
    return enter_method(initializer);
}

std::uint8_t const* VMState::initialize_static_class(std::uint8_t const* resume, std::uint32_t* top, VMClass* owner) {
    stack_top = top;
    return run_pending_initializer(resume, owner);
}

std::uint8_t const* VMState::initialize_class_for_static_invoke(std::uint8_t const* resume, VMClass* owner) {
    return run_pending_initializer(resume, owner);
}

void VMState::native_invoke_instance_method(VMClass const* declaring_class, RuntimeMethod const* method) {
    if (method == nullptr) {
        throw_runtime_exception_at_current_instruction(this, abstract_method_error_name());
    }
    if ((method->flags & static_method_flag) != 0) {
        throw_runtime_exception_at_current_instruction(this, incompatible_class_change_error_name());
    }
    auto const receiver = stack_top[1 - static_cast<std::int32_t>(method->frame_words)];
    if (receiver == 0) {
        throw_null_pointer_exception(instruction_pointer);
    }
    auto const* const receiver_class = load_value<VMClass const*>(objects[receiver]);
    if (!receiver_class->derives_from(declaring_class)) {
        throw_runtime_exception_at_current_instruction(this, abstract_method_error_name());
    }
    std::uint8_t stack_marker = 0;
    if (&stack_marker < native_stack_limit) {
        throw_runtime_exception(this, nullptr, "Stack overflow");
    }
    auto const* const saved_instruction = instruction_pointer;
    instruction_pointer = return_to_native_instruction();
    method->invoke(this, method);
    if (instruction_pointer != return_to_native_instruction()) {
        ++interpreter_depth;
        interpret();
        --interpreter_depth;
    }
    instruction_pointer = saved_instruction;
}

void VMState::native_invoke_virtual_method(MethodReference const* reference) {
    auto const argument_slots = static_cast<std::uint16_t>(reference->frame_words);
    auto const receiver = stack_top[1 - static_cast<std::int32_t>(argument_slots)];
    if (receiver == 0) {
        throw_null_pointer_exception(instruction_pointer);
    }
    auto const* const receiver_class = load_value<VMClass const*>(objects[receiver]);
    auto const* const method = receiver_class->find_method(reference);
    if (method == nullptr) {
        throw_runtime_exception_at_current_instruction(this, abstract_method_error_name());
    }
    if ((method->flags & static_method_flag) != 0) {
        throw_runtime_exception_at_current_instruction(this, incompatible_class_change_error_name());
    }
    std::uint8_t stack_marker = 0;
    if (&stack_marker < native_stack_limit) {
        throw_runtime_exception(this, nullptr, "Stack overflow");
    }
    auto const* const saved_instruction = instruction_pointer;
    instruction_pointer = return_to_native_instruction();
    method->invoke(this, method);
    if (instruction_pointer != return_to_native_instruction()) {
        ++interpreter_depth;
        interpret();
        --interpreter_depth;
    }
    instruction_pointer = saved_instruction;
}

void VMState::initialize_class(VMClass* vm_class) {
    std::uint8_t stack_marker = 0;
    for (auto const* initializer = vm_class->pending_static_initializer(this); initializer != nullptr;
         initializer = vm_class->pending_static_initializer(this)) {
        if (&stack_marker < native_stack_limit) {
            throw_runtime_exception(this, nullptr, "Stack overflow");
        }
        auto const* const saved_instruction = instruction_pointer;
        instruction_pointer = return_to_native_instruction();
        initializer->invoke(this, initializer);
        if (instruction_pointer != return_to_native_instruction()) {
            ++interpreter_depth;
            interpret();
            --interpreter_depth;
        }
        instruction_pointer = saved_instruction;
    }
}

namespace {
constexpr std::size_t MAXIMUM_DIMENSION_COUNT = 0x100;

constexpr std::uint32_t low_surrogate_mask = 0xfc00;

constexpr std::uint32_t LOW_SURROGATE_PAYLOAD_MASK = 0x3ff;

constexpr std::uint32_t SURROGATE_BLOCK_INDEX = 0x1b;

constexpr std::uint32_t HIGH_SURROGATE_BLOCK_INDEX = 0x36;

struct Utf16ToUtf8Converter {
    std::uint16_t pending_unit;
    std::uint8_t has_pending_unit;
    std::uint8_t unpaired_surrogate_seen;
    std::uint8_t finished;

    void append(std::uint32_t unit, std::string& text);
};

void Utf16ToUtf8Converter::append(std::uint32_t unit, std::string& text) {
    if (finished != 0) {
        return;
    }
    if (has_pending_unit != 0) {
        if ((unit & low_surrogate_mask) != 0xdc00) {
            has_pending_unit = 0;
            unpaired_surrogate_seen = 1;
            return;
        }
        unit &= LOW_SURROGATE_PAYLOAD_MASK;
        has_pending_unit = 0;
    } else if (unit >> 11 >= SURROGATE_BLOCK_INDEX) {
        if (unit >> 10 <= HIGH_SURROGATE_BLOCK_INDEX) {
            pending_unit = static_cast<std::uint16_t>(unit);
            has_pending_unit = 1;
            return;
        }
        if (unit < 0xe000) {
            unpaired_surrogate_seen = 1;
            return;
        }
    }
    std::array<std::uint8_t, 3> bytes{};
    std::size_t count = 3;
    if (unit <= 0x7f) {
        bytes[0] = static_cast<std::uint8_t>(unit);
        count = 1;
    } else if (unit <= 0x7ff) {
        bytes[0] = static_cast<std::uint8_t>((unit >> 6) + 0xc0);
        bytes[1] = static_cast<std::uint8_t>(0x80 | (unit & 0x3f));
        count = 2;
    } else {
        bytes[0] = static_cast<std::uint8_t>((unit >> 12) | 0xe0);
        bytes[1] = static_cast<std::uint8_t>(0x80 | ((unit >> 6) & 0x3f));
        bytes[2] = static_cast<std::uint8_t>(0x80 | (unit & 0x3f));
    }
    for (std::size_t index = 0; index < count; ++index) {
        if (bytes[index] == 0) {
            finished = 1;
            return;
        }
        text.push_back(static_cast<char>(bytes[index]));
    }
}
}

void VMState::push_new_reference(std::uint32_t handle) {
    *type_slot(stack_top + 1) = StackSlotType::reference;
    ++stack_top;
    *stack_top = handle;
}

std::uint8_t const* VMState::new_object(std::uint8_t const* operands) {
    auto* const resume = operands + 2;
    auto* const vm_class = constant<ClassConstant>(load_unsigned_16(operands)).target;
    if (!vm_class->static_initialized) {
        if (auto const* initializer = vm_class->pending_static_initializer(this); initializer != nullptr) {
            instruction_pointer = operands - 1;
            auto const frame_offset = static_cast<std::uint32_t>(static_cast<std::uint64_t>(frame - stack_base));
            push_call_frame(operands - 1, frame_offset);
            return enter_method(initializer);
        }
    }
    auto* const machine = virtual_machine;
    auto const handle = machine->allocate(resume, this, vm_class->object_words(nullptr), vm_class, true, nullptr);
    push_new_reference(handle);
    virtual_machine->unprotect_ref(handle);
    return resume;
}

std::uint32_t VMState::allocate_array(std::uint8_t const* resume, VMClass* array_class, std::int32_t length, bool clear, bool permanent) {
    auto const words = static_cast<VMBuiltInTypeArrayClass const*>(array_class)->array_words(length);
    if (words == 0) {
        throw_runtime_exception(this, resume, out_of_memory_error_name());
    }
    ObjectLock lock;
    auto* const machine = virtual_machine;
    auto const handle = permanent ? machine->allocate_permanent(resume, this, words, array_class, clear, &lock)
                                  : machine->allocate(resume, this, words, array_class, clear, &lock);
    lock.words[ARRAY_LENGTH_WORD] = static_cast<std::uint32_t>(length);
    return handle;
}

std::uint32_t VMState::allocate_reference_array(std::uint8_t const* resume, VMClass* component_class, std::int32_t length) {
    auto* const array_class = virtual_machine->find_array_class(this, component_class, 1);
    auto const words = VMReferenceTypeArrayClass::reference_array_words(length);
    if (words == 0) {
        throw_runtime_exception(this, resume, out_of_memory_error_name());
    }
    ObjectLock lock;
    auto const handle = virtual_machine->allocate(resume, this, words, array_class, true, &lock);
    lock.words[ARRAY_LENGTH_WORD] = static_cast<std::uint32_t>(length);
    return handle;
}

ProtectedReference VMState::adopted_reference(std::uint32_t handle) const {
    ProtectedReference reference;
    reference.handle = handle;
    if (handle != 0) {
        reference.virtual_machine = virtual_machine;
    }
    return reference;
}

std::uint32_t VMState::create_char_array(std::uint8_t const* resume, wchar_t const* characters, std::int32_t length, bool permanent) {
    auto* const array_class = virtual_machine->primitive_array_class(this, PrimitiveArrayElementType::character);
    if (length < 0) {
        throw_runtime_exception(this, resume, "InternalError: invalid string length in intern_createCharArray");
    }
    auto const array = allocate_array(resume, array_class, length, false, permanent);
    if (length != 0) {
        if (array == 0) {
            throw_null_pointer_exception(resume);
        }
        auto* const elements = objects[array];
        for (std::int32_t index = 0; index < length; ++index) {
            store_element(elements, static_cast<std::size_t>(index), static_cast<std::uint16_t>(characters[index]));
        }
    }
    return array;
}

std::uint32_t VMState::create_string(std::uint8_t const* resume, wchar_t const* characters, std::int32_t length, bool permanent) {
    auto const array = create_char_array(resume, characters, length, permanent);
    auto* const machine = virtual_machine;
    auto* const string_class = machine->string_class;
    auto const characters_word = machine->string_characters_word;
    std::uint32_t string;
    {
        ObjectLock lock;
        auto const words = string_class->object_words(nullptr);
        string = permanent ? machine->allocate_permanent(resume, this, words, string_class, true, &lock)
                           : machine->allocate(resume, this, words, string_class, true, &lock);
        lock.words[characters_word] = array;
    }
    virtual_machine->unprotect_ref(array);
    return string;
}

std::uint32_t VMState::create_string_from_utf8(std::uint8_t const* resume, std::string const& text) {
    TempStringTemplate<256> characters;
    characters.assign_utf8_string(text);
    auto const length = characters.length;
    if (length >= INT32_MAX) {
        throw_runtime_exception(this, resume, out_of_memory_error_name());
    }
    auto const string = create_string(resume, characters.characters, static_cast<std::int32_t>(length), false);
    return string;
}

std::uint32_t VMState::intern_string_constant(std::uint8_t const* resume, VStringW const& text) {
    for (auto const handle : virtual_machine->reserved_handles) {
        if (handle == 0) {
            throw_null_pointer_exception(resume);
        }
        auto const characters_handle = objects[handle][virtual_machine->string_characters_word];
        if (characters_handle == 0) {
            throw_null_pointer_exception(resume);
        }
        auto const* const array_words = objects[characters_handle];
        auto const* const array_class = static_cast<VMBuiltInTypeArrayClass const*>(load_value<VMClass const*>(array_words));
        if (array_class->element_type != PrimitiveArrayElementType::character) {
            continue;
        }
        auto const length = text.size();
        if (length != static_cast<std::size_t>(static_cast<std::int32_t>(array_words[ARRAY_LENGTH_WORD]))) {
            continue;
        }
        auto const* const characters = text.c_str();
        if (length == 0) {
            return handle;
        }
        std::size_t index = 0;
        while (index < length && load_element<std::uint16_t>(array_words, index) == static_cast<std::uint16_t>(characters[index])) {
            ++index;
        }
        if (index >= length) {
            return handle;
        }
    }
    auto const length = text.size();
    if (length >= INT32_MAX) {
        throw_runtime_exception(this, resume, "InternalError: constant string too large");
    }
    auto const handle = create_string(resume, text.c_str(), static_cast<std::int32_t>(length), true);
    virtual_machine->reserved_handles.push_back(handle);
    virtual_machine->unprotect_ref(handle);
    return handle;
}

ProtectedReference VMState::native_create_string(VStringW const& text) {
    auto const length = text.size();
    if (length >= INT32_MAX) {
        throw_runtime_exception_at_current_instruction(this, out_of_memory_error_name());
    }
    auto* const resume = instruction_pointer;
    return adopted_reference(create_string(resume, text.c_str(), static_cast<std::int32_t>(length), false));
}

ProtectedReference VMState::native_create_string_from_utf8(std::string const& text) {
    return adopted_reference(create_string_from_utf8(instruction_pointer, text));
}

ProtectedReference VMState::native_create_char_array(VStringW const& text) {
    auto const length = text.size();
    if (length >= INT32_MAX) {
        throw_runtime_exception_at_current_instruction(this, out_of_memory_error_name());
    }
    return adopted_reference(create_char_array(instruction_pointer, text.c_str(), static_cast<std::int32_t>(length), false));
}

ProtectedReference VMState::native_create_int_array(std::int32_t length, std::int32_t const* values) {
    ASSERT(static_cast<std::uint32_t>(length) < std::uint32_t(INT32_MAX));
    auto* const array_class = virtual_machine->primitive_array_class(this, PrimitiveArrayElementType::integer);
    auto const handle = allocate_array(instruction_pointer, array_class, length, values == nullptr, false);
    auto reference = adopted_reference(handle);
    if (handle == 0) {
        throw_null_pointer_exception(instruction_pointer);
    }
    if (length != 0) {
        auto* const elements = objects[handle];
        for (std::int32_t index = 0; index < length; ++index) {
            store_element(elements, static_cast<std::size_t>(index), values[index]);
        }
    }
    return reference;
}

ProtectedReference VMState::native_create_byte_array(std::int32_t length, std::uint8_t const* values) {
    ASSERT(static_cast<std::uint32_t>(length) < std::uint32_t(INT32_MAX));
    auto* const array_class = virtual_machine->primitive_array_class(this, PrimitiveArrayElementType::byte_value);
    auto const handle = allocate_array(instruction_pointer, array_class, length, values == nullptr, false);
    auto reference = adopted_reference(handle);
    if (handle == 0) {
        throw_null_pointer_exception(instruction_pointer);
    }
    if (length != 0) {
        auto* const elements = objects[handle];
        for (std::int32_t index = 0; index < length; ++index) {
            store_element(elements, static_cast<std::size_t>(index), values[index]);
        }
    }
    return reference;
}

ProtectedReference VMState::native_get_static_reference(NativeField const* field) {
    auto* const vm_class = field->owner;
    if (!vm_class->static_initialized) {
        initialize_class(vm_class);
    }
    auto const handle = vm_class->static_words[field->word];
    auto* const machine = virtual_machine;
    ProtectedReference reference;
    reference.handle = handle;
    if (handle == 0) {
        reference.virtual_machine = nullptr;
        return reference;
    }
    machine->protect_ref(handle);
    reference.virtual_machine = machine;
    return reference;
}

void VMState::native_set_static_reference(NativeField const* field, ProtectedReference const& value) {
    auto* const vm_class = field->owner;
    if (!vm_class->static_initialized) {
        initialize_class(vm_class);
    }
    vm_class->static_words[field->word] = value.handle;
}

ProtectedReference VMState::native_create_instance(ClassName const* name) {
    auto* const vm_class = virtual_machine->find_class(this, name, 1);
    if (!vm_class->static_initialized) {
        initialize_class(vm_class);
    }
    auto* const machine = virtual_machine;
    auto* const resume = instruction_pointer;
    auto const words = vm_class->object_words(nullptr);
    auto const handle = machine->allocate(resume, this, words, vm_class, true, nullptr);
    auto created = adopted_reference(handle);
    native_push_reference(created);
    auto* const constructed_class = virtual_machine->find_class(this, name, 1);
    native_invoke_instance_method(constructed_class, constructed_class->find_declared_method(&constructor_method()));
    return created;
}

void VMState::native_get_utf8_string(std::uint32_t handle, std::string* text) const {
    auto const* const words = checked_object_words(handle);
    auto const* const object_class = load_value<VMClass const*>(words);
    auto* const machine = virtual_machine;
    if (object_class != machine->string_class) {
        throw_runtime_exception(this, instruction_pointer, "InternalError: not a string in native_getString");
    }
    auto const* const array = checked_object_words(words[machine->string_characters_word]);
    auto const length = std::bit_cast<std::int32_t>(array[ARRAY_LENGTH_WORD]);
    text->clear();
    text->reserve(static_cast<std::size_t>(static_cast<std::int64_t>(length)) * 2);
    Utf16ToUtf8Converter converter;
    converter.has_pending_unit = 0;
    converter.unpaired_surrogate_seen = 0;
    converter.finished = 0;
    for (std::int32_t index = 0; index < length; ++index) {
        converter.append(load_element<std::uint16_t>(array, static_cast<std::size_t>(index)), *text);
    }
}

void VMState::native_get_string(std::uint32_t handle, VStringW* text) const {
    auto const* const words = checked_object_words(handle);
    auto const* const object_class = load_value<VMClass const*>(words);
    auto* const machine = virtual_machine;
    if (object_class != machine->string_class) {
        throw_runtime_exception(this, instruction_pointer, "InternalError: not a string in native_getString");
    }
    auto const* const array = checked_object_words(words[machine->string_characters_word]);
    auto const length = std::bit_cast<std::int32_t>(array[ARRAY_LENGTH_WORD]);
    text->resize(static_cast<std::size_t>(static_cast<std::int64_t>(length)));
    for (std::int32_t index = 0; index < length; ++index) {
        text->set_character(static_cast<std::size_t>(index), load_element<std::uint16_t>(array, static_cast<std::size_t>(index)));
    }
}

void VMState::native_get_char_array_string(std::uint32_t handle, VStringW* text) const {
    auto const* const array = checked_object_words(handle);
    auto const length = std::bit_cast<std::int32_t>(array[ARRAY_LENGTH_WORD]);
    text->resize(static_cast<std::size_t>(static_cast<std::int64_t>(length)));
    for (std::int32_t index = 0; index < length; ++index) {
        text->set_character(static_cast<std::size_t>(index), load_element<std::uint16_t>(array, static_cast<std::size_t>(index)));
    }
}

void VMState::native_get_byte_array(std::uint32_t handle, std::vector<std::uint8_t>* bytes) const {
    auto const* const array = checked_object_words(handle);
    auto const length = std::bit_cast<std::int32_t>(array[ARRAY_LENGTH_WORD]);
    bytes->resize(static_cast<std::size_t>(static_cast<std::int64_t>(length)));
    for (std::int32_t index = 0; index < length; ++index) {
        (*bytes)[static_cast<std::size_t>(index)] = load_element<std::uint8_t>(array, static_cast<std::size_t>(index));
    }
}

ObjectLock VMState::native_lock_object(std::uint32_t handle) const {
    return ObjectLock(checked_object_words(handle), virtual_machine);
}

ProtectedReference VMState::native_create_object(VMClass* vm_class) {
    if (!vm_class->static_initialized) {
        initialize_class(vm_class);
    }
    auto* const machine = virtual_machine;
    auto* const resume = instruction_pointer;
    auto const handle = machine->allocate(resume, this, vm_class->object_words(nullptr), vm_class, true, nullptr);
    return adopted_reference(handle);
}

ProtectedReference VMState::native_construct_object(VMClass* vm_class, RuntimeMethod const* constructor) {
    if (!vm_class->static_initialized) {
        initialize_class(vm_class);
    }
    auto* const machine = virtual_machine;
    auto* const resume = instruction_pointer;
    auto const handle = machine->allocate(resume, this, vm_class->object_words(nullptr), vm_class, true, nullptr);
    auto created = adopted_reference(handle);
    native_push_reference(created);
    native_invoke_instance_method(vm_class, constructor);
    return created;
}

std::uint8_t const* VMState::new_primitive_array(std::uint8_t const* operands) {
    auto const type = static_cast<PrimitiveArrayElementType>(operands[0]);
    auto* const resume = operands + 1;
    auto const length = std::bit_cast<std::int32_t>(*stack_top);
    --stack_top;
    if (length < 0) {
        throw_runtime_exception(this, resume, "NegativeArraySizeException");
    }
    auto* const array_class = virtual_machine->primitive_array_class(this, type);
    auto const handle = allocate_array(resume, array_class, length, true, false);
    push_new_reference(handle);
    virtual_machine->unprotect_ref(handle);
    return resume;
}

std::uint8_t const* VMState::new_reference_array(std::uint8_t const* operands) {
    auto const index = load_unsigned_16(operands);
    auto* const resume = operands + 2;
    auto const length = std::bit_cast<std::int32_t>(*stack_top);
    --stack_top;
    if (length < 0) {
        throw_runtime_exception(this, resume, "NegativeArraySizeException");
    }
    auto const handle = allocate_reference_array(resume, constant<ClassConstant>(index).target, length);
    push_new_reference(handle);
    virtual_machine->unprotect_ref(handle);
    return resume;
}

std::uint32_t VMState::allocate_multi_dimensional_array(std::uint8_t const* resume, VMClass* array_class, std::int32_t const* dimensions,
                                                        std::int32_t index, std::int32_t count) {
    auto const saved_garbage_collection = allows_garbage_collection;
    allows_garbage_collection = false;
    std::int32_t length = 0;
    if (index < count) {
        length = dimensions[index];
    }
    auto const* const array = static_cast<VMArrayClass const*>(array_class);
    if (array->primitive_element) {
        auto const handle = allocate_array(resume, array_class, length, true, false);
        allows_garbage_collection = saved_garbage_collection;
        return handle;
    }
    auto* const component = const_cast<VMClass*>(static_cast<VMReferenceTypeArrayClass const*>(array)->component_class);
    auto* const element_class = component->as_array_class();
    if (element_class == nullptr) {
        auto const handle = allocate_reference_array(resume, component, length);
        allows_garbage_collection = saved_garbage_collection;
        return handle;
    }
    auto const handle = allocate_reference_array(resume, element_class, length);
    if (length < 1) {
        allows_garbage_collection = saved_garbage_collection;
        return handle;
    }
    ++index;
    if (handle == 0) {
        allocate_multi_dimensional_array(resume, element_class, dimensions, index, count);
        throw_null_pointer_exception(resume);
    }
    for (std::int32_t position = 0; position < length; ++position) {
        auto const element = allocate_multi_dimensional_array(resume, element_class, dimensions, index, count);
        objects[handle][array_elements_word + static_cast<std::uint32_t>(position)] = element;
        virtual_machine->unprotect_ref(element);
    }
    allows_garbage_collection = saved_garbage_collection;
    return handle;
}

std::uint8_t const* VMState::new_multi_dimensional_array(std::uint8_t const* operands) {
    auto const index = load_unsigned_16(operands);
    auto const count = operands[2];
    std::array<std::int32_t, MAXIMUM_DIMENSION_COUNT> dimensions;
    for (auto position = count; position > 0; --position) {
        dimensions[position - 1] = std::bit_cast<std::int32_t>(*stack_top);
        --stack_top;
    }
    auto* const resume = operands + 3;
    auto const handle = allocate_multi_dimensional_array(resume, constant<ClassConstant>(index).target, dimensions.data(), 0, count);
    push_new_reference(handle);
    virtual_machine->unprotect_ref(handle);
    return resume;
}

namespace {
constexpr std::uint32_t QUICKENABLE_WORD_LIMIT = 0x10000;
}

void VMState::patch_operand(std::uint8_t* operands, std::uint8_t opcode, std::uint32_t word) {
    operands[-1] = opcode;
    store_value(operands, static_cast<std::uint16_t>(word & 0xffff));
}

void VMState::throw_null_pointer_exception(std::uint8_t const* instruction_pointer) const {
    throw_runtime_exception(this, instruction_pointer, null_pointer_exception_name());
}

void VMState::throw_array_index_out_of_bounds_exception(std::uint8_t const* instruction_pointer) const {
    throw_runtime_exception(this, instruction_pointer, array_index_out_of_bounds_exception_name());
}

void VMState::throw_invalid_opcode(std::uint8_t const* instruction_pointer) const {
    auto const opcode = *instruction_pointer;
    std::string message = "InternalError: Invalid opcode: ";
    message.append(opcode_name(opcode, nullptr));
    std::array<char, 0x14> number;
    std::snprintf(number.data(), number.size(), " (%d)", static_cast<int>(opcode));
    message.append(number.data());
    throw_runtime_exception(this, instruction_pointer, message.c_str());
}

VMClass const* VMState::class_of_object(std::uint32_t handle) const {
    return load_value<VMClass const*>(object_words(handle));
}

std::uint8_t const* VMState::invoke_interface(std::uint8_t const* operands, std::uint32_t* top) {
    auto const& constant = this->constant<InterfaceMethodConstant>(load_value<std::uint16_t>(operands));
    auto const* resume = operands + 2;
    auto const receiver = *(top - constant.argument_words);
    if (receiver == 0) {
        throw_null_pointer_exception(resume);
    }
    auto const* receiver_class = class_of_object(receiver);
    instruction_pointer = resume;
    stack_top = top;
    for (auto const& table : receiver_class->interface_method_tables) {
        if (table.interface == constant.interface) {
            auto const* method = table.methods[constant.method_index];
            method->invoke(this, method);
            return instruction_pointer;
        }
    }
    return nullptr;
}

std::uint32_t* VMState::store_reference_array_element(std::uint8_t const* instruction, std::uint32_t* top) {
    *type_slot(top) = StackSlotType::value;
    auto const index = top[-1];
    auto const value = top[0];
    *type_slot(top - 2) = StackSlotType::value;
    auto const array = top[-2];
    if (array == 0) {
        throw_null_pointer_exception(instruction);
    }
    auto* words = object_words(array);
    if (index >= words[ARRAY_LENGTH_WORD]) {
        throw_array_index_out_of_bounds_exception(instruction);
    }
    if (value != 0) {
        auto const* array_class = static_cast<VMReferenceTypeArrayClass const*>(load_value<VMClass const*>(words));
        if (!class_of_object(value)->assignable(array_class->component_class)) {
            throw_runtime_exception(this, instruction, array_store_exception_name());
        }
    }
    words[array_elements_word + index] = value;
    return top - 3;
}

std::uint8_t const* VMState::check_cast(std::uint8_t const* operands, std::uint32_t* top) {
    auto const handle = *top;
    if (handle == 0) {
        return operands + 2;
    }
    stack_top = top;
    auto const* target = constant<ClassConstant>(load_value<std::uint16_t>(operands)).target;
    if (!class_of_object(handle)->assignable(target)) {
        throw_runtime_exception(this, operands, "ClassCastException");
    }
    return operands + 2;
}

std::uint8_t const* VMState::instanceof(std::uint8_t const* operands, std::uint32_t* top) {
    auto const handle = *top;
    auto result = false;
    if (handle != 0) {
        stack_top = top;
        auto const* target = constant<ClassConstant>(load_value<std::uint16_t>(operands)).target;
        result = class_of_object(handle)->assignable(target);
    }
    *type_slot(top) = StackSlotType::value;
    *top = result ? 1 : 0;
    return operands + 2;
}

std::uint8_t const* VMState::get_field(std::uint8_t* operands) {
    auto const& constant = this->constant<InstanceFieldConstant>(load_value<std::uint16_t>(operands));
    auto const* resume = operands + 2;
    auto const type = constant.type;
    auto const word = constant.word;
    *type_slot(stack_top) = StackSlotType::value;
    auto const handle = *stack_top;
    --stack_top;
    if (handle == 0) {
        throw_null_pointer_exception(resume);
    }
    auto const* words = object_words(handle);
    auto const quickenable = (word >> 16) == 0;
    switch (type) {
    case FieldType::integer:
    case FieldType::float_value: {
        if (quickenable) {
            auto const opcode = type == FieldType::integer ? Opcode::patched_getfield_int : Opcode::patched_getfield_float;
            patch_operand(operands, static_cast<std::uint8_t>(opcode), word);
        }
        auto* const top = stack_top;
        top[1] = words[word];
        stack_top = top + 1;
        return resume;
    }
    case FieldType::reference: {
        if (quickenable) {
            patch_operand(operands, static_cast<std::uint8_t>(Opcode::patched_getfield_ref), word);
        }
        auto* const top = stack_top;
        auto const value = words[word];
        *type_slot(top + 1) = StackSlotType::reference;
        top[1] = value;
        stack_top = top + 1;
        return resume;
    }
    case FieldType::double_value:
    case FieldType::long_value: {
        if (quickenable) {
            auto const opcode = type == FieldType::double_value ? Opcode::patched_getfield_double : Opcode::patched_getfield_long;
            patch_operand(operands, static_cast<std::uint8_t>(opcode), word);
        }
        auto* const top = stack_top;
        store_value(top + 1, load_value<std::uint64_t>(words + word));
        stack_top = top + 2;
        return resume;
    }
    case FieldType::unresolved:
        break;
    }
    std::abort();
}

std::uint8_t const* VMState::put_field(std::uint8_t* operands) {
    auto const& constant = this->constant<InstanceFieldConstant>(load_value<std::uint16_t>(operands));
    auto const* resume = operands + 2;
    auto const type = constant.type;
    auto const word = constant.word;
    auto const pop_receiver = [&] {
        *type_slot(stack_top) = StackSlotType::value;
        auto const handle = *stack_top;
        --stack_top;
        if (handle == 0) {
            throw_null_pointer_exception(resume);
        }
        return object_words(handle);
    };
    auto const patch = [&](Opcode opcode) {
        if (word < QUICKENABLE_WORD_LIMIT) {
            patch_operand(operands, static_cast<std::uint8_t>(opcode), word);
        }
    };
    switch (type) {
    case FieldType::integer:
    case FieldType::float_value: {
        auto const value = *stack_top;
        --stack_top;
        auto* words = pop_receiver();
        words[word] = value;
        patch(type == FieldType::integer ? Opcode::patched_putfield_int : Opcode::patched_putfield_float);
        return resume;
    }
    case FieldType::reference: {
        *type_slot(stack_top) = StackSlotType::value;
        auto const value = *stack_top;
        --stack_top;
        auto* words = pop_receiver();
        words[word] = value;
        patch(Opcode::patched_putfield_ref);
        return resume;
    }
    case FieldType::double_value:
    case FieldType::long_value: {
        auto const value = load_value<std::uint64_t>(stack_top - 1);
        stack_top -= 2;
        auto* words = pop_receiver();
        store_value(words + word, value);
        patch(type == FieldType::double_value ? Opcode::patched_putfield_double : Opcode::patched_putfield_long);
        return resume;
    }
    case FieldType::unresolved:
        break;
    }
    std::abort();
}

void VMState::push_call_frame(std::uint8_t const* resume, std::uint32_t frame_offset) {
    frames.push_back({.method = method, .instruction_pointer = resume, .frame_offset = frame_offset});
}

std::uint8_t const* VMState::enter_method(RuntimeMethod const* entered) {
    auto const non_argument_words = entered->non_argument_local_words;
    auto const reserved_words = entered->maximum_stack_words + non_argument_words;
    auto* top = stack_top;
    auto const used_words = top - stack_base + 1;
    auto const required_words = std::uint64_t{reserved_words} + static_cast<std::uint64_t>(used_words);
    if (required_words > stack_capacity) {
        top = grow_stack(required_words, top);
    }
    auto* const entered_top = top + non_argument_words;
    auto* const entered_frame = entered_top - entered->local_words + 1;
    stack_top = entered_top;
    frame = entered_frame;
    type_frame = type_slot(entered_frame);
    method = entered;
    constant_pool = entered->constant_pool;
    instruction_pointer = entered->code;
    return entered->code;
}

void VMState::enter_method_with_frame(RuntimeMethod const* entered) {
    auto const frame_offset = static_cast<std::uint32_t>(static_cast<std::uint64_t>(frame - stack_base));
    push_call_frame(instruction_pointer, frame_offset);
    enter_method(entered);
}

void VMState::native_yield(std::int32_t first_parameter, std::int32_t second_parameter) {
    if (interpreter_depth != 0) {
        throw_runtime_exception_at_current_instruction(this, "InternalError: native_yield only works from top process");
    }
    yielded = true;
    yield_parameters[0] = first_parameter;
    yield_parameters[1] = second_parameter;
    yield_instruction_pointer = instruction_pointer;
    instruction_pointer = return_to_native_instruction();
}

std::uint8_t const* VMState::execute_intrinsic(std::uint8_t const* operands, std::uint32_t* top) {
    auto const* resume = operands + 1;
    auto const unary_double = [&](double (*function)(double)) {
        store_value(top - 1, function(load_value<double>(top - 1)));
        stack_top = top;
        return resume;
    };
    auto const binary_double = [&](double (*function)(double, double)) {
        store_value(top - 3, function(load_value<double>(top - 3), load_value<double>(top - 1)));
        stack_top = top - 2;
        return resume;
    };
    switch (static_cast<Intrinsic>(*operands)) {
    case Intrinsic::yield:
        stack_top = top;
        active = false;
        return return_to_native_instruction();
    case Intrinsic::initialize_string_class: {
        stack_top = top;
        virtual_machine->resolve_string_class();
        auto const* initializer = virtual_machine->string_class->pending_static_initializer(this);
        if (initializer == nullptr) {
            return resume;
        }
        auto const* instruction = operands - 1;
        instruction_pointer = instruction;
        auto const frame_offset = static_cast<std::uint32_t>(static_cast<std::uint64_t>(frame - stack_base));
        push_call_frame(instruction, frame_offset);
        return enter_method(initializer);
    }
    case Intrinsic::push_reference: {
        auto const value = load_value<std::uint32_t>(operands + 1);
        *type_slot(top + 1) = StackSlotType::reference;
        top[1] = value;
        stack_top = top + 1;
        return operands + 5;
    }
    case Intrinsic::sin:
        return unary_double([](double value) { return std::sin(value); });
    case Intrinsic::cos:
        return unary_double([](double value) { return std::cos(value); });
    case Intrinsic::tan:
        return unary_double([](double value) { return std::tan(value); });
    case Intrinsic::sqrt:
        return unary_double([](double value) { return std::sqrt(value); });
    case Intrinsic::to_radians:
        return unary_double([](double value) { return engine::radians(value); });
    case Intrinsic::to_degrees:
        return unary_double([](double value) { return value * 0x1.ca5dc1a63c1f8p5; });
    case Intrinsic::acos:
        return unary_double([](double value) { return std::acos(value); });
    case Intrinsic::asin:
        return unary_double([](double value) { return std::asin(value); });
    case Intrinsic::atan:
        return unary_double([](double value) { return std::atan(value); });
    case Intrinsic::exp:
        return unary_double([](double value) { return std::exp(value); });
    case Intrinsic::log:
        return unary_double([](double value) { return std::log(value); });
    case Intrinsic::floor:
        return unary_double([](double value) { return std::floor(value); });
    case Intrinsic::ceil:
        return unary_double([](double value) { return std::ceil(value); });
    case Intrinsic::pow:
        return binary_double([](double base, double exponent) { return std::pow(base, exponent); });
    case Intrinsic::atan2:
        return binary_double([](double y, double x) { return std::atan2(y, x); });
    case Intrinsic::abs_int: {
        auto const value = std::bit_cast<std::int32_t>(*top);
        *top = value < 0 ? 0u - static_cast<std::uint32_t>(value) : static_cast<std::uint32_t>(value);
        stack_top = top;
        return resume;
    }
    case Intrinsic::abs_float:
        *top = std::bit_cast<std::uint32_t>(std::fabs(std::bit_cast<float>(*top)));
        stack_top = top;
        return resume;
    case Intrinsic::abs_double:
        return unary_double([](double value) { return std::fabs(value); });
    case Intrinsic::abs_long: {
        auto const value = load_value<std::int64_t>(top - 1);
        store_value(top - 1, value < 0 ? 0ull - static_cast<std::uint64_t>(value) : static_cast<std::uint64_t>(value));
        stack_top = top;
        return resume;
    }
    case Intrinsic::min_int: {
        auto const right = std::bit_cast<std::int32_t>(top[0]);
        auto const left = std::bit_cast<std::int32_t>(top[-1]);
        top[-1] = std::bit_cast<std::uint32_t>(right < left ? right : left);
        stack_top = top - 1;
        return resume;
    }
    case Intrinsic::max_int: {
        auto const right = std::bit_cast<std::int32_t>(top[0]);
        auto const left = std::bit_cast<std::int32_t>(top[-1]);
        top[-1] = std::bit_cast<std::uint32_t>(left > right ? left : right);
        stack_top = top - 1;
        return resume;
    }
    case Intrinsic::min_float: {
        auto const right = std::bit_cast<float>(top[0]);
        auto const left = std::bit_cast<float>(top[-1]);
        top[-1] = std::bit_cast<std::uint32_t>(right < left ? right : left);
        stack_top = top - 1;
        return resume;
    }
    case Intrinsic::max_float: {
        auto const right = std::bit_cast<float>(top[0]);
        auto const left = std::bit_cast<float>(top[-1]);
        top[-1] = std::bit_cast<std::uint32_t>(left < right ? right : left);
        stack_top = top - 1;
        return resume;
    }
    case Intrinsic::min_double: {
        auto const right = load_value<double>(top - 1);
        auto const left = load_value<double>(top - 3);
        store_value(top - 3, right < left ? right : left);
        stack_top = top - 2;
        return resume;
    }
    case Intrinsic::max_double: {
        auto const right = load_value<double>(top - 1);
        auto const left = load_value<double>(top - 3);
        store_value(top - 3, left < right ? right : left);
        stack_top = top - 2;
        return resume;
    }
    case Intrinsic::min_long: {
        auto const right = load_value<std::int64_t>(top - 1);
        auto const left = load_value<std::int64_t>(top - 3);
        store_value(top - 3, right < left ? right : left);
        stack_top = top - 2;
        return resume;
    }
    case Intrinsic::max_long: {
        auto const right = load_value<std::int64_t>(top - 1);
        auto const left = load_value<std::int64_t>(top - 3);
        store_value(top - 3, left > right ? left : right);
        stack_top = top - 2;
        return resume;
    }
    case Intrinsic::random: {
        auto* machine = virtual_machine;
        auto const high = static_cast<std::int64_t>(machine->random_bits(26)) << 27;
        auto const low = static_cast<std::int64_t>(machine->random_bits(27));
        store_value(top + 1, static_cast<double>(high + low) * 0x1p-53);
        stack_top = top + 2;
        return resume;
    }
    }
    std::abort();
}

namespace {
struct InterpreterStep {
    VMState& state;
    InterpreterCursor& cursor;
    std::uint8_t const* instruction = nullptr;
    std::uint32_t* top = nullptr;

    static char const* division_by_zero_exception_name() {
        return "ArithmeticException: / by zero";
    }

    static char const* remainder_by_zero_exception_name() {
        return "ArithmeticException: % by zero";
    }

    bool continue_at(std::uint8_t const* next) {
        cursor.instruction = next;
        cursor.top = top;
        return true;
    }

    bool advance(std::ptrdiff_t length) {
        return continue_at(instruction + length);
    }

    bool push_word(std::uint32_t value, std::ptrdiff_t length) {
        top[1] = value;
        ++top;
        return advance(length);
    }

    bool push_wide(std::uint64_t value, std::ptrdiff_t length) {
        store_value(top + 1, value);
        top += 2;
        return advance(length);
    }

    bool push_reference(std::uint32_t value, std::ptrdiff_t length) {
        *state.type_slot(top + 1) = StackSlotType::reference;
        top[1] = value;
        ++top;
        return advance(length);
    }

    bool load_local(std::size_t index, std::ptrdiff_t length) {
        return push_word(state.frame[index], length);
    }

    bool load_wide_local(std::size_t index, std::ptrdiff_t length) {
        return push_wide(load_value<std::uint64_t>(state.frame + index), length);
    }

    bool load_reference_local(std::size_t index, std::ptrdiff_t length) {
        return push_reference(state.frame[index], length);
    }

    bool store_local(std::size_t index, std::ptrdiff_t length) {
        state.type_frame[index] = StackSlotType::value;
        state.frame[index] = *top;
        --top;
        return advance(length);
    }

    bool store_wide_local(std::size_t index, std::ptrdiff_t length) {
        state.type_frame[index] = StackSlotType::value;
        state.type_frame[index + 1] = StackSlotType::value;
        store_value(state.frame + index, load_value<std::uint64_t>(top - 1));
        top -= 2;
        return advance(length);
    }

    bool store_reference_local(std::size_t index, std::ptrdiff_t length) {
        state.type_frame[index] = StackSlotType::reference;
        *state.type_slot(top) = StackSlotType::value;
        state.frame[index] = *top;
        --top;
        return advance(length);
    }

    std::uint8_t const* next() const {
        return instruction + 1;
    }

    std::uint32_t* array_words(std::uint32_t handle) const {
        if (handle == 0) {
            state.throw_null_pointer_exception(next());
        }
        return state.object_words(handle);
    }

    void check_index(std::uint32_t const* words, std::uint32_t index) const {
        if (index >= words[ARRAY_LENGTH_WORD]) {
            state.throw_array_index_out_of_bounds_exception(next());
        }
    }

    template <typename Element>
    bool load_array_element() {
        auto* const slot = top - 1;
        auto* words = array_words(*slot);
        auto const index = *top;
        check_index(words, index);
        auto const element = load_element<Element>(words, index);
        auto const value = static_cast<std::uint32_t>(static_cast<std::conditional_t<std::is_signed_v<Element>, std::int32_t, std::uint32_t>>(element));
        *state.type_slot(slot) = StackSlotType::value;
        *slot = value;
        top = slot;
        return advance(1);
    }

    bool load_reference_array_element() {
        auto* const slot = top - 1;
        auto* words = array_words(*slot);
        auto const index = *top;
        check_index(words, index);
        *slot = words[array_elements_word + index];
        top = slot;
        return advance(1);
    }

    bool load_double_array_element() {
        auto const index = *top;
        auto* const slot = top - 1;
        *state.type_slot(slot) = StackSlotType::value;
        auto* words = array_words(*slot);
        check_index(words, index);
        store_value(slot, load_element<std::uint64_t>(words, index));
        return advance(1);
    }

    template <typename Element>
    bool store_array_element() {
        auto const index = top[-1];
        auto const value = top[0];
        *state.type_slot(top - 2) = StackSlotType::value;
        auto* words = array_words(top[-2]);
        check_index(words, index);
        top -= 3;
        store_element(words, index, static_cast<Element>(value));
        return advance(1);
    }

    bool store_double_array_element() {
        auto const value = load_value<std::uint64_t>(top - 1);
        auto const index = top[-2];
        *state.type_slot(top - 3) = StackSlotType::value;
        auto* words = array_words(top[-3]);
        check_index(words, index);
        top -= 4;
        store_element(words, index, value);
        return advance(1);
    }

    template <typename Operation>
    bool int_binary(Operation operation) {
        auto const right = top[0];
        --top;
        *top = operation(*top, right);
        return advance(1);
    }

    template <typename Operation>
    bool long_binary(Operation operation) {
        auto const right = load_value<std::uint64_t>(top - 1);
        auto const left = load_value<std::uint64_t>(top - 3);
        store_value(top - 3, operation(left, right));
        top -= 2;
        return advance(1);
    }

    template <typename Operation>
    bool float_binary(Operation operation) {
        auto const right = std::bit_cast<float>(top[0]);
        --top;
        *top = std::bit_cast<std::uint32_t>(operation(std::bit_cast<float>(*top), right));
        return advance(1);
    }

    template <typename Operation>
    bool double_binary(Operation operation) {
        auto const right = load_value<double>(top - 1);
        auto const left = load_value<double>(top - 3);
        store_value(top - 3, operation(left, right));
        top -= 2;
        return advance(1);
    }

    bool branch_on_value(bool taken) {
        --top;
        return advance(taken_or_next(instruction, taken));
    }

    bool branch_on_comparison(bool taken) {
        top -= 2;
        return advance(taken_or_next(instruction, taken));
    }

    bool returned(std::uint32_t* returned_top) {
        top = returned_top;
        return continue_at(state.instruction_pointer);
    }

    bool after_call() {
        top = state.stack_top;
        return continue_at(state.instruction_pointer);
    }

    bool continue_with_stack(std::uint8_t const* next) {
        top = state.stack_top;
        return continue_at(next);
    }

    std::uint32_t* object_words_at(std::uint32_t handle, std::uint8_t const* exception_instruction) const {
        if (handle == 0) {
            state.throw_null_pointer_exception(exception_instruction);
        }
        return state.object_words(handle);
    }

    std::uint32_t* static_storage() const {
        return state.constant<StaticFieldConstant>(unsigned_operand(instruction)).storage;
    }

    ValueConstant const& value_constant(std::size_t index) const {
        return state.constant<ValueConstant>(index);
    }

    bool load_constant(std::size_t index, std::ptrdiff_t length) {
        top = value_constant(index).handler(&state, &state.constant_pool[index], top);
        return advance(length);
    }

    bool table_switch() {
        auto const key = std::bit_cast<std::int32_t>(*top);
        --top;
        auto const* operands = instruction + 1;
        operands += (0u - static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(operands))) & 3;
        auto const* target = operands;
        auto const low = load_value<std::int32_t>(operands + 4);
        if (key >= low) {
            auto const high = load_value<std::int32_t>(operands + 8);
            if (high >= key) {
                auto const index = static_cast<std::uint32_t>(key) - static_cast<std::uint32_t>(low);
                target = operands + 8 + std::uint64_t{index * 4 + 4};
            }
        }
        return advance(load_value<std::int32_t>(target));
    }

    bool invoke_virtual() {
        auto const& constant = state.constant<VirtualMethodConstant>(unsigned_operand(instruction));
        auto const* resume = instruction + 3;
        auto const receiver = *(top - constant.argument_words);
        state.stack_top = top;
        if (receiver == 0) {
            state.throw_null_pointer_exception(resume);
        }
        auto const* invoked = state.class_of_object(receiver)->virtual_methods[constant.virtual_index];
        state.instruction_pointer = resume;
        invoked->invoke(&state, invoked);
        return after_call();
    }

    bool invoke_special() {
        auto const& constant = state.constant<VirtualMethodConstant>(unsigned_operand(instruction));
        auto const* resume = instruction + 3;
        auto const receiver = *(top - constant.argument_words);
        if (receiver == 0) {
            state.throw_null_pointer_exception(resume);
        }
        auto const* invoked = constant.method;
        state.stack_top = top;
        state.instruction_pointer = resume;
        invoked->invoke(&state, invoked);
        return after_call();
    }

    bool invoke_static() {
        state.stack_top = top;
        auto const& constant = state.constant<StaticMethodConstant>(unsigned_operand(instruction));
        auto const* resume = instruction + 3;
        if (!constant.owner->static_initialized) {
            return continue_with_stack(state.initialize_class_for_static_invoke(resume, constant.owner));
        }
        auto const* invoked = constant.method;
        state.instruction_pointer = resume;
        invoked->invoke(&state, invoked);
        return after_call();
    }

    bool array_length() {
        auto const handle = *top;
        if (handle == 0) {
            state.throw_null_pointer_exception(next());
        }
        auto const length = state.object_words(handle)[ARRAY_LENGTH_WORD];
        *state.type_slot(top) = StackSlotType::value;
        *top = length;
        return advance(1);
    }

    bool get_field_word() {
        auto const* resume = instruction + 3;
        auto const* words = object_words_at(*top, resume);
        auto const value = words[unsigned_operand(instruction)];
        *state.type_slot(top) = StackSlotType::value;
        *top = value;
        return continue_at(resume);
    }

    bool put_field_word() {
        auto const value = top[0];
        *state.type_slot(top - 1) = StackSlotType::value;
        auto const handle = top[-1];
        if (handle == 0) {
            state.throw_null_pointer_exception(next());
        }
        top -= 2;
        state.object_words(handle)[unsigned_operand(instruction)] = value;
        return advance(3);
    }

    bool get_field_wide() {
        auto const word = unsigned_operand(instruction);
        auto const* resume = instruction + 3;
        *state.type_slot(top) = StackSlotType::value;
        auto const* words = object_words_at(*top, resume);
        store_value(top, load_value<std::uint64_t>(words + word));
        ++top;
        return continue_at(resume);
    }

    bool put_field_wide() {
        auto const word = unsigned_operand(instruction);
        auto const* resume = instruction + 3;
        auto const value = load_value<std::uint64_t>(top - 1);
        *state.type_slot(top - 2) = StackSlotType::value;
        auto* words = object_words_at(top[-2], resume);
        store_value(words + word, value);
        top -= 3;
        return continue_at(resume);
    }

    bool get_field_reference() {
        auto const* resume = instruction + 3;
        auto const* words = object_words_at(*top, resume);
        *top = words[unsigned_operand(instruction)];
        return continue_at(resume);
    }

    bool put_field_reference() {
        auto const word = unsigned_operand(instruction);
        auto const* resume = instruction + 3;
        *state.type_slot(top) = StackSlotType::value;
        auto const value = top[0];
        *state.type_slot(top - 1) = StackSlotType::value;
        auto* words = object_words_at(top[-1], resume);
        words[word] = value;
        top -= 2;
        return continue_at(resume);
    }

    bool duplicate_pair() {
        state.stack_top = top;
        auto const first = state.take_typed_slot();
        auto const second = state.take_typed_slot();
        auto* const base = state.stack_top + 1;
        state.place_typed_slot(base, second);
        state.place_typed_slot(base + 1, first);
        state.place_typed_slot(base + 2, second);
        state.place_typed_slot(base + 3, first);
        top = base + 3;
        return advance(1);
    }

    bool swap() {
        std::swap(top[-1], top[0]);
        auto* const types = state.type_slot(top);
        std::swap(types[-1], types[0]);
        return advance(1);
    }

    bool duplicate() {
        auto* const types = state.type_slot(top);
        types[1] = types[0];
        top[1] = top[0];
        ++top;
        return advance(1);
    }

    bool divide_int(bool remainder) {
        auto const divisor = std::bit_cast<std::int32_t>(top[0]);
        if (divisor == 0) {
            throw_runtime_exception(&state, next(), remainder ? remainder_by_zero_exception_name() : division_by_zero_exception_name());
        }
        --top;
        auto const dividend = std::bit_cast<std::int32_t>(*top);
        *top = std::bit_cast<std::uint32_t>(remainder ? division_remainder(dividend, divisor) : divided(dividend, divisor));
        return advance(1);
    }

    bool divide_long(bool remainder) {
        auto const divisor = load_value<std::int64_t>(top - 1);
        if (divisor == 0) {
            throw_runtime_exception(&state, next(), remainder ? remainder_by_zero_exception_name() : division_by_zero_exception_name());
        }
        auto const dividend = load_value<std::int64_t>(top - 3);
        store_value(top - 3, remainder ? division_remainder(dividend, divisor) : divided(dividend, divisor));
        top -= 2;
        return advance(1);
    }

    bool execute(Opcode opcode);

private:
    static std::uint16_t unsigned_operand(std::uint8_t const* instruction) {
        return load_value<std::uint16_t>(instruction + 1);
    }

    static std::ptrdiff_t branch_offset(std::uint8_t const* instruction) {
        return load_value<std::int16_t>(instruction + 1);
    }

    static std::ptrdiff_t taken_or_next(std::uint8_t const* instruction, bool taken) {
        if (taken) {
            return branch_offset(instruction);
        }
        return 3;
    }
};

bool InterpreterStep::execute(Opcode opcode) {
    switch (opcode) {
    case Opcode::nop:
        return advance(1);
    case Opcode::aconst_null:
        return push_reference(0, 1);
    case Opcode::iconst_m1:
        return push_word(0xffffffff, 1);
    case Opcode::iconst_0:
        return push_word(0, 1);
    case Opcode::iconst_1:
        return push_word(1, 1);
    case Opcode::iconst_2:
        return push_word(2, 1);
    case Opcode::iconst_3:
        return push_word(3, 1);
    case Opcode::iconst_4:
        return push_word(4, 1);
    case Opcode::iconst_5:
        return push_word(5, 1);
    case Opcode::lconst_0:
        return push_wide(0, 1);
    case Opcode::lconst_1:
        return push_wide(1, 1);
    case Opcode::fconst_0:
        return push_word(0, 1);
    case Opcode::fconst_1:
        return push_word(0x3f800000, 1);
    case Opcode::fconst_2:
        return push_word(0x40000000, 1);
    case Opcode::dconst_0:
        return push_wide(0, 1);
    case Opcode::dconst_1:
        return push_wide(0x3ff0000000000000, 1);
    case Opcode::bipush:
        return push_word(std::bit_cast<std::uint32_t>(std::int32_t{static_cast<std::int8_t>(instruction[1])}), 2);
    case Opcode::sipush:
        return push_word(std::bit_cast<std::uint32_t>(std::int32_t{load_value<std::int16_t>(instruction + 1)}), 3);
    case Opcode::ldc:
        return load_constant(instruction[1], 2);
    case Opcode::ldc_w:
    case Opcode::ldc2_w:
        return load_constant(unsigned_operand(instruction), 3);
    case Opcode::iload:
    case Opcode::fload:
        return load_local(instruction[1], 2);
    case Opcode::lload:
    case Opcode::dload:
        return load_wide_local(instruction[1], 2);
    case Opcode::aload:
        return load_reference_local(instruction[1], 2);
    case Opcode::iload_0:
    case Opcode::fload_0:
        return load_local(0, 1);
    case Opcode::iload_1:
    case Opcode::fload_1:
        return load_local(1, 1);
    case Opcode::iload_2:
    case Opcode::fload_2:
        return load_local(2, 1);
    case Opcode::iload_3:
    case Opcode::fload_3:
        return load_local(3, 1);
    case Opcode::lload_0:
    case Opcode::dload_0:
        return load_wide_local(0, 1);
    case Opcode::lload_1:
    case Opcode::dload_1:
        return load_wide_local(1, 1);
    case Opcode::lload_2:
    case Opcode::dload_2:
        return load_wide_local(2, 1);
    case Opcode::lload_3:
    case Opcode::dload_3:
        return load_wide_local(3, 1);
    case Opcode::aload_0:
        return load_reference_local(0, 1);
    case Opcode::aload_1:
        return load_reference_local(1, 1);
    case Opcode::aload_2:
        return load_reference_local(2, 1);
    case Opcode::aload_3:
        return load_reference_local(3, 1);
    case Opcode::iaload:
    case Opcode::faload:
        return load_array_element<std::uint32_t>();
    case Opcode::laload:
        top = state.load_wide_array_element(next(), top);
        return advance(1);
    case Opcode::daload:
        return load_double_array_element();
    case Opcode::aaload:
        return load_reference_array_element();
    case Opcode::baload:
        return load_array_element<std::int8_t>();
    case Opcode::caload:
        return load_array_element<std::uint16_t>();
    case Opcode::saload:
        return load_array_element<std::int16_t>();
    case Opcode::istore:
    case Opcode::fstore:
        return store_local(instruction[1], 2);
    case Opcode::lstore:
    case Opcode::dstore:
        return store_wide_local(instruction[1], 2);
    case Opcode::astore:
        return store_reference_local(instruction[1], 2);
    case Opcode::istore_0:
    case Opcode::fstore_0:
        return store_local(0, 1);
    case Opcode::istore_1:
    case Opcode::fstore_1:
        return store_local(1, 1);
    case Opcode::istore_2:
    case Opcode::fstore_2:
        return store_local(2, 1);
    case Opcode::istore_3:
    case Opcode::fstore_3:
        return store_local(3, 1);
    case Opcode::lstore_0:
    case Opcode::dstore_0:
        return store_wide_local(0, 1);
    case Opcode::lstore_1:
    case Opcode::dstore_1:
        return store_wide_local(1, 1);
    case Opcode::lstore_2:
    case Opcode::dstore_2:
        return store_wide_local(2, 1);
    case Opcode::lstore_3:
    case Opcode::dstore_3:
        return store_wide_local(3, 1);
    case Opcode::astore_0:
        return store_reference_local(0, 1);
    case Opcode::astore_1:
        return store_reference_local(1, 1);
    case Opcode::astore_2:
        return store_reference_local(2, 1);
    case Opcode::astore_3:
        return store_reference_local(3, 1);
    case Opcode::iastore:
    case Opcode::fastore:
        return store_array_element<std::uint32_t>();
    case Opcode::lastore:
        top = state.store_wide_array_element(next(), top);
        return advance(1);
    case Opcode::dastore:
        return store_double_array_element();
    case Opcode::aastore:
        top = state.store_reference_array_element(next(), top);
        return advance(1);
    case Opcode::bastore:
        return store_array_element<std::uint8_t>();
    case Opcode::castore:
    case Opcode::sastore:
        return store_array_element<std::uint16_t>();
    case Opcode::pop:
        *state.type_slot(top) = StackSlotType::value;
        --top;
        return advance(1);
    case Opcode::pop2: {
        auto* const types = state.type_slot(top);
        types[-1] = StackSlotType::value;
        types[0] = StackSlotType::value;
        top -= 2;
        return advance(1);
    }
    case Opcode::dup:
        return duplicate();
    case Opcode::dup_x1:
        top = state.duplicate_top_below_second(top);
        return advance(1);
    case Opcode::dup_x2:
        top = state.duplicate_top_below_third(top);
        return advance(1);
    case Opcode::dup2:
        return duplicate_pair();
    case Opcode::dup2_x1:
        top = state.duplicate_pair_below_third(top);
        return advance(1);
    case Opcode::dup2_x2:
        top = state.duplicate_pair_below_fourth(top);
        return advance(1);
    case Opcode::swap:
        return swap();
    case Opcode::iadd:
        return int_binary([](std::uint32_t left, std::uint32_t right) { return left + right; });
    case Opcode::ladd:
        return long_binary([](std::uint64_t left, std::uint64_t right) { return left + right; });
    case Opcode::fadd:
        return float_binary([](float left, float right) { return right + left; });
    case Opcode::dadd:
        return double_binary([](double left, double right) { return right + left; });
    case Opcode::isub:
        return int_binary([](std::uint32_t left, std::uint32_t right) { return left - right; });
    case Opcode::lsub:
        return long_binary([](std::uint64_t left, std::uint64_t right) { return left - right; });
    case Opcode::fsub:
        return float_binary([](float left, float right) { return left - right; });
    case Opcode::dsub:
        return double_binary([](double left, double right) { return left - right; });
    case Opcode::imul:
        return int_binary([](std::uint32_t left, std::uint32_t right) { return left * right; });
    case Opcode::lmul:
        return long_binary([](std::uint64_t left, std::uint64_t right) { return left * right; });
    case Opcode::fmul:
        return float_binary([](float left, float right) { return right * left; });
    case Opcode::dmul:
        return double_binary([](double left, double right) { return right * left; });
    case Opcode::idiv:
        return divide_int(false);
    case Opcode::ldiv:
        return divide_long(false);
    case Opcode::fdiv:
        return float_binary([](float left, float right) { return left / right; });
    case Opcode::ddiv:
        return double_binary([](double left, double right) { return left / right; });
    case Opcode::irem:
        return divide_int(true);
    case Opcode::lrem:
        return divide_long(true);
    case Opcode::frem:
        return float_binary([](float left, float right) { return std::fmod(left, right); });
    case Opcode::drem:
        return double_binary([](double left, double right) { return std::fmod(left, right); });
    case Opcode::ineg:
        *top = 0u - *top;
        return advance(1);
    case Opcode::lneg:
        store_value(top - 1, 0ull - load_value<std::uint64_t>(top - 1));
        return advance(1);
    case Opcode::fneg:
        *top = std::bit_cast<std::uint32_t>(-std::bit_cast<float>(*top));
        return advance(1);
    case Opcode::dneg:
        store_value(top - 1, -load_value<double>(top - 1));
        return advance(1);
    case Opcode::ishl:
        return int_binary([](std::uint32_t left, std::uint32_t right) { return left << (right & 31); });
    case Opcode::lshl:
        return long_binary([](std::uint64_t left, std::uint64_t right) { return left << (right & 63); });
    case Opcode::ishr:
        return int_binary([](std::uint32_t left,
                             std::uint32_t right) { return std::bit_cast<std::uint32_t>(std::bit_cast<std::int32_t>(left) >> (right & 31)); });
    case Opcode::lshr:
        return long_binary([](std::uint64_t left, std::uint64_t right) {
            return static_cast<std::uint64_t>(shift_right_long(static_cast<std::int64_t>(left), static_cast<std::int64_t>(right)));
        });
    case Opcode::iushr:
        return int_binary([](std::uint32_t left, std::uint32_t right) { return left >> (right & 31); });
    case Opcode::lushr:
        return long_binary([](std::uint64_t left, std::uint64_t right) { return left >> (right & 63); });
    case Opcode::iand:
        return int_binary([](std::uint32_t left, std::uint32_t right) { return left & right; });
    case Opcode::land:
        return long_binary([](std::uint64_t left, std::uint64_t right) { return left & right; });
    case Opcode::ior:
        return int_binary([](std::uint32_t left, std::uint32_t right) { return left | right; });
    case Opcode::lor:
        return long_binary([](std::uint64_t left, std::uint64_t right) { return left | right; });
    case Opcode::ixor:
        return int_binary([](std::uint32_t left, std::uint32_t right) { return left ^ right; });
    case Opcode::lxor:
        return long_binary([](std::uint64_t left, std::uint64_t right) { return left ^ right; });
    case Opcode::iinc: {
        auto& local = state.frame[instruction[1]];
        local += static_cast<std::uint32_t>(std::int32_t{static_cast<std::int8_t>(instruction[2])});
        return advance(3);
    }
    case Opcode::i2l:
        store_value(top, std::int64_t{std::bit_cast<std::int32_t>(*top)});
        ++top;
        return advance(1);
    case Opcode::i2f:
        *top = std::bit_cast<std::uint32_t>(static_cast<float>(std::bit_cast<std::int32_t>(*top)));
        return advance(1);
    case Opcode::i2d:
        store_value(top, static_cast<double>(std::bit_cast<std::int32_t>(*top)));
        ++top;
        return advance(1);
    case Opcode::l2i: {
        auto const value = load_value<std::uint64_t>(top - 1);
        --top;
        *top = static_cast<std::uint32_t>(value);
        return advance(1);
    }
    case Opcode::l2f: {
        auto const value = load_value<std::int64_t>(top - 1);
        --top;
        *top = std::bit_cast<std::uint32_t>(static_cast<float>(value));
        return advance(1);
    }
    case Opcode::l2d:
        store_value(top - 1, static_cast<double>(load_value<std::int64_t>(top - 1)));
        return advance(1);
    case Opcode::f2i:
        *top = std::bit_cast<std::uint32_t>(float_to_int(std::bit_cast<float>(*top)));
        return advance(1);
    case Opcode::f2l:
        store_value(top, float_to_long(std::bit_cast<float>(*top)));
        ++top;
        return advance(1);
    case Opcode::f2d:
        store_value(top, static_cast<double>(std::bit_cast<float>(*top)));
        ++top;
        return advance(1);
    case Opcode::d2i: {
        auto const value = load_value<double>(top - 1);
        --top;
        *top = std::bit_cast<std::uint32_t>(double_to_int(value));
        return advance(1);
    }
    case Opcode::d2l:
        store_value(top - 1, double_to_long(load_value<double>(top - 1)));
        return advance(1);
    case Opcode::d2f: {
        auto const value = load_value<double>(top - 1);
        --top;
        *top = std::bit_cast<std::uint32_t>(static_cast<float>(value));
        return advance(1);
    }
    case Opcode::i2b:
        *top = std::bit_cast<std::uint32_t>(std::int32_t{static_cast<std::int8_t>(*top & 0xff)});
        return advance(1);
    case Opcode::i2c:
        *top = *top & 0xffff;
        return advance(1);
    case Opcode::i2s:
        *top = std::bit_cast<std::uint32_t>(std::int32_t{static_cast<std::int16_t>(*top & 0xffff)});
        return advance(1);
    case Opcode::lcmp: {
        auto const right = load_value<std::int64_t>(top - 1);
        auto const left = load_value<std::int64_t>(top - 3);
        top -= 3;
        *top = std::bit_cast<std::uint32_t>(static_cast<std::int32_t>(left > right) - static_cast<std::int32_t>(left < right));
        return advance(1);
    }
    case Opcode::fcmpl: {
        auto const right = std::bit_cast<float>(top[0]);
        --top;
        auto const left = std::bit_cast<float>(*top);
        std::int32_t result = -1;
        if (left > right) {
            result = 1;
        } else if (left == right) {
            result = 0;
        }
        *top = std::bit_cast<std::uint32_t>(result);
        return advance(1);
    }
    case Opcode::fcmpg: {
        auto const right = std::bit_cast<float>(top[0]);
        --top;
        auto const left = std::bit_cast<float>(*top);
        std::int32_t result = 1;
        if (left < right) {
            result = -1;
        } else if (left == right) {
            result = 0;
        }
        *top = std::bit_cast<std::uint32_t>(result);
        return advance(1);
    }
    case Opcode::dcmpl: {
        auto const left = load_value<double>(top - 3);
        auto const right = load_value<double>(top - 1);
        top -= 3;
        std::int32_t result = -1;
        if (left > right) {
            result = 1;
        } else if (left == right) {
            result = 0;
        }
        *top = std::bit_cast<std::uint32_t>(result);
        return advance(1);
    }
    case Opcode::dcmpg: {
        auto const left = load_value<double>(top - 3);
        auto const right = load_value<double>(top - 1);
        top -= 3;
        std::int32_t result = 1;
        if (left < right) {
            result = -1;
        } else if (left == right) {
            result = 0;
        }
        *top = std::bit_cast<std::uint32_t>(result);
        return advance(1);
    }
    case Opcode::ifeq:
        return branch_on_value(top[0] == 0);
    case Opcode::ifne:
        return branch_on_value(top[0] != 0);
    case Opcode::iflt:
        return branch_on_value(std::bit_cast<std::int32_t>(top[0]) < 0);
    case Opcode::ifge:
        return branch_on_value(std::bit_cast<std::int32_t>(top[0]) >= 0);
    case Opcode::ifgt:
        return branch_on_value(std::bit_cast<std::int32_t>(top[0]) > 0);
    case Opcode::ifle:
        return branch_on_value(std::bit_cast<std::int32_t>(top[0]) <= 0);
    case Opcode::if_icmpeq:
        return branch_on_comparison(top[-1] == top[0]);
    case Opcode::if_icmpne:
        return branch_on_comparison(top[-1] != top[0]);
    case Opcode::if_icmplt:
        return branch_on_comparison(std::bit_cast<std::int32_t>(top[-1]) < std::bit_cast<std::int32_t>(top[0]));
    case Opcode::if_icmpge:
        return branch_on_comparison(std::bit_cast<std::int32_t>(top[-1]) >= std::bit_cast<std::int32_t>(top[0]));
    case Opcode::if_icmpgt:
        return branch_on_comparison(std::bit_cast<std::int32_t>(top[-1]) > std::bit_cast<std::int32_t>(top[0]));
    case Opcode::if_icmple:
        return branch_on_comparison(std::bit_cast<std::int32_t>(top[-1]) <= std::bit_cast<std::int32_t>(top[0]));
    case Opcode::if_acmpeq:
    case Opcode::if_acmpne: {
        *state.type_slot(top) = StackSlotType::value;
        auto const right = top[0];
        *state.type_slot(top - 1) = StackSlotType::value;
        auto const left = top[-1];
        auto const equal = left == right;
        return branch_on_comparison(opcode == Opcode::if_acmpeq ? equal : !equal);
    }
    case Opcode::go_to:
        return advance(branch_offset(instruction));
    case Opcode::tableswitch:
        return table_switch();
    case Opcode::lookupswitch: {
        auto const key = std::bit_cast<std::int32_t>(*top);
        --top;
        return continue_at(state.lookup_switch_target(instruction, key));
    }
    case Opcode::ireturn:
        return returned(state.return_int(top));
    case Opcode::lreturn:
        return returned(state.return_long(top));
    case Opcode::freturn:
        return returned(state.return_float(top));
    case Opcode::dreturn:
        return returned(state.return_double(top));
    case Opcode::areturn:
        return returned(state.return_reference(top));
    case Opcode::return_void:
        return returned(state.return_void(top));
    case Opcode::getstatic:
        return continue_with_stack(state.get_static_field(const_cast<std::uint8_t*>(next()), top));
    case Opcode::putstatic:
        return continue_with_stack(state.put_static_field(const_cast<std::uint8_t*>(next()), top));
    case Opcode::getfield:
        state.stack_top = top;
        return continue_with_stack(state.get_field(const_cast<std::uint8_t*>(next())));
    case Opcode::putfield:
        state.stack_top = top;
        return continue_with_stack(state.put_field(const_cast<std::uint8_t*>(next())));
    case Opcode::invokevirtual:
        return invoke_virtual();
    case Opcode::invokespecial:
        return invoke_special();
    case Opcode::invokestatic:
        return invoke_static();
    case Opcode::invokeinterface:
        return continue_with_stack(state.invoke_interface(next(), top));
    case Opcode::new_object:
        state.stack_top = top;
        return continue_with_stack(state.new_object(next()));
    case Opcode::newarray:
        state.stack_top = top;
        return continue_with_stack(state.new_primitive_array(next()));
    case Opcode::anewarray:
        state.stack_top = top;
        return continue_with_stack(state.new_reference_array(next()));
    case Opcode::arraylength:
        return array_length();
    case Opcode::checkcast:
        return continue_at(state.check_cast(next(), top));
    case Opcode::instanceof:
        return continue_at(state.instanceof(next(), top));
    case Opcode::wide:
        return continue_with_stack(state.execute_wide(next(), top));
    case Opcode::multianewarray:
        state.stack_top = top;
        return continue_with_stack(state.new_multi_dimensional_array(next()));
    case Opcode::ifnull:
    case Opcode::ifnonnull: {
        *state.type_slot(top) = StackSlotType::value;
        auto const value = *top;
        --top;
        auto const taken = opcode == Opcode::ifnull ? value == 0 : value != 0;
        return advance(taken_or_next(instruction, taken));
    }
    case Opcode::goto_w:
        return advance(load_value<std::int32_t>(instruction + 1));
    case Opcode::native_internal:
        return continue_with_stack(state.execute_intrinsic(next(), top));
    case Opcode::return_to_native:
        state.stack_top = top;
        return false;
    case Opcode::patched_getfield_float:
    case Opcode::patched_getfield_int:
        return get_field_word();
    case Opcode::patched_putfield_float:
    case Opcode::patched_putfield_int:
        return put_field_word();
    case Opcode::patched_getfield_long:
    case Opcode::patched_getfield_double:
        return get_field_wide();
    case Opcode::patched_putfield_long:
    case Opcode::patched_putfield_double:
        return put_field_wide();
    case Opcode::patched_getfield_ref:
        return get_field_reference();
    case Opcode::patched_putfield_ref:
        return put_field_reference();
    case Opcode::patched_getstatic_float:
    case Opcode::patched_getstatic_int:
        return push_word(*static_storage(), 3);
    case Opcode::patched_putstatic_float:
    case Opcode::patched_putstatic_int: {
        auto* const storage = static_storage();
        *storage = *top;
        --top;
        return advance(3);
    }
    case Opcode::patched_getstatic_double:
        return push_wide(load_value<std::uint64_t>(static_storage()), 3);
    case Opcode::patched_putstatic_double: {
        auto* const storage = static_storage();
        store_value(storage, load_value<std::uint64_t>(top - 1));
        top -= 2;
        return advance(3);
    }
    case Opcode::patched_getstatic_ref:
        return push_reference(*static_storage(), 3);
    case Opcode::patched_putstatic_ref: {
        auto* const storage = static_storage();
        *state.type_slot(top) = StackSlotType::value;
        *storage = *top;
        --top;
        return advance(3);
    }
    case Opcode::ldc_int:
    case Opcode::ldc_float:
        return push_word(value_constant(instruction[1]).value[0], 2);
    case Opcode::ldc_w_int:
    case Opcode::ldc_w_float:
        return push_word(value_constant(unsigned_operand(instruction)).value[0], 3);
    case Opcode::ldc2_w_double:
        return push_wide(load_value<std::uint64_t>(value_constant(unsigned_operand(instruction)).value.data()), 3);
    case Opcode::label:
    case Opcode::comment:
    case Opcode::lookupswitch_header:
    case Opcode::lookupswitch_entry:
    case Opcode::tableswitch_header:
    case Opcode::tableswitch_entry:
        break;
    }
    state.throw_invalid_opcode(instruction);
}
}

bool VMState::interpret_instruction(InterpreterCursor& cursor) {
    InterpreterStep step{.state = *this, .cursor = cursor, .instruction = cursor.instruction, .top = cursor.top};
    return step.execute(static_cast<Opcode>(*cursor.instruction));
}

void VMState::interpret() {
    InterpreterCursor cursor{.instruction = instruction_pointer, .top = stack_top};
    while (interpret_instruction(cursor)) {
    }
}

VMState::VMState(VirtualMachine* machine) {
    set_virtual_machine(machine);
    reset();
}

void VMState::set_second_mode_blocked(bool blocked) {
    if ((second_mode_blocked != 0) == blocked) {
        return;
    }
    if (virtual_machine != nullptr) {
        auto& leaving = blocked ? virtual_machine->third_mode_count : virtual_machine->second_mode_count;
        auto& entering = blocked ? virtual_machine->second_mode_count : virtual_machine->third_mode_count;
        std::atomic_ref{leaving}.fetch_sub(1, std::memory_order_acq_rel);
        std::atomic_ref{entering}.fetch_add(1, std::memory_order_acq_rel);
    }
    second_mode_blocked = blocked;
}

void VMState::add_resource(std::string const& name, FilePath const& path) {
    resources.try_emplace(ResourceName(name), path);
}

VMState::~VMState() {
    synthetic_class.reset();
    cached_objects.clear();
    native_objects.clear();
    resources.clear();
}

namespace {
constexpr std::uint64_t MAXIMUM_STACK_WORDS = 0x40000;
}

std::uint32_t* VMState::grow_stack(std::uint64_t required_words, std::uint32_t* top) {
    if (required_words > MAXIMUM_STACK_WORDS) {
        throw_runtime_exception(this, instruction_pointer, "Stack overflow");
    }
    auto const top_index = top - stack_base;
    stack_words.resize(required_words);
    stack_base = stack_words.data();
    stack_capacity = required_words;
    type_words.resize(required_words);
    type_stack_base = type_words.data();
    stack_top = nullptr;
    frame = nullptr;
    type_frame = nullptr;
    return stack_base + top_index;
}

void VMState::native_cache_object(std::uint32_t entity, void const* type, RefObject* object) {
    auto& cached = cached_objects[{entity, type}];
    if (cached.get() == object) {
        return;
    }
    cached = IntrusivePointer<RefObject>::retained(object);
}

void VMState::native_set_native_object(std::uint32_t const* type, RefObject* object) {
    auto& native_object = native_objects[*type];
    if (native_object.get() == object) {
        return;
    }
    native_object = IntrusivePointer<RefObject>::retained(object);
}

IntrusivePointer<RefObject> VMState::native_get_native_object(std::uint32_t const* type) const {
    auto const found = native_objects.find(*type);
    if (found == native_objects.end()) {
        return {};
    }
    return found->second;
}
}
