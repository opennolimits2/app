#include "engine/allege.hpp"
#include "engine/nlvm/constant_pool.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/vm_exception.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/renderer.hpp"
#include "engine/nlvm/class_name.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::nlvm {
namespace {
constexpr std::uint32_t synthetic_method_flags = 0x2008;
constexpr std::uint32_t static_synthetic_method_flags = 0x8;
constexpr std::uint32_t STATIC_SYNTHETIC_CODE_SIZE = 0x7;
constexpr std::uint8_t INVOKE_STATIC_OPCODE = 0xb8;
constexpr std::uint32_t SYNTHETIC_MAXIMUM_STACK_WORDS = 3;
constexpr std::uint32_t SYNTHETIC_CODE_SIZE = 0xe;
constexpr std::uint32_t SYNTHETIC_INSTANCE_CODE_SIZE = 0xb;
constexpr std::uint32_t public_flag = 0x1;
constexpr std::uint32_t static_flag = 0x8;
constexpr std::uint32_t abstract_flag = 0x400;
constexpr std::uint8_t NATIVE_INTERNAL_OPCODE = 0xcb;
constexpr std::uint8_t NEW_OBJECT_OPCODE = 0xbb;
constexpr std::uint8_t DUPLICATE_OPCODE = 0x59;
constexpr std::uint8_t INVOKE_SPECIAL_OPCODE = 0xb7;
constexpr std::uint8_t INVOKE_VIRTUAL_OPCODE = 0xb6;
constexpr std::uint8_t INITIALIZE_STRING_CLASS_INTRINSIC = 1;
constexpr std::uint8_t YIELD_INTRINSIC = 0;

}

void VMState::start_synthetic_call(ClassName const* class_name, MethodReference const* method) {
    auto* const machine = virtual_machine;
    machine->link_and_install();
    if (synthetic_class != nullptr && call_mode == CallMode::cached_call &&
        cached_class_name.equals(instance_class_name) && cached_method.key == method->key) {
        start_call(synthetic_method);
        return;
    }
    auto* const instance_class = machine->find_class(this, &instance_class_name, 1);
    if (!instance_class->derives_from_name(*class_name)) {
        auto instance_name = instance_class_name.to_string();
        slashes_to_dots(instance_name);
        std::string message(instance_name);
        message.append(" is not an instance of ");
        {
            auto required_name = class_name->to_string();
            instance_name = std::move(required_name);
        }
        slashes_to_dots(instance_name);
        message.append(instance_name);
        throw_runtime_exception_with_text(this, instruction_pointer, message);
    }
    if ((instance_class->access_flags & abstract_flag) != 0) {
        auto instance_name = instance_class_name.to_string();
        std::string message("Cannot create instance of abstract class: ");
        slashes_to_dots(instance_name);
        message.append(instance_name);
        throw_runtime_exception_with_text(this, instruction_pointer, message);
    }
    if (instance_class->is_interface) {
        auto instance_name = instance_class_name.to_string();
        std::string message("Cannot create instance of instance: ");
        slashes_to_dots(instance_name);
        message.append(instance_name);
        throw_runtime_exception_with_text(this, instruction_pointer, message);
    }
    auto const* const target_method = instance_class->find_method(method);
    if (target_method == nullptr || (target_method->flags & (public_flag | static_flag)) != public_flag) {
        std::string message("NoSuchMethodError: ");
        auto const instance_name = instance_class_name.to_string();
        message.append(method->description(instance_name, public_flag));
        throw_runtime_exception_with_text(this, instruction_pointer, message);
    }
    synthetic_class.reset();
    synthetic_method = nullptr;
    call_mode = CallMode::cached_call;
    cached_class_name.assign(instance_class_name);
    cached_method = *method;
    cached_instance_handle = 0;
    call_instance_cached = false;
    {
        FilePath source_file;
        synthetic_class = std::make_unique<VMClass>(0, 0, 1, source_file.text);
    }
    std::vector<std::int32_t> const no_lines;
    auto created_method = std::make_unique<RuntimeMethod>(synthetic_class.get(), "", "()V", synthetic_method_flags, &no_lines);
    synthetic_method = created_method.get();
    synthetic_method->maximum_stack_words = SYNTHETIC_MAXIMUM_STACK_WORDS;
    auto& pool = synthetic_class->constant_pool;
    std::uint16_t class_name_index;
    {
        auto const instance_name = instance_class_name.to_string();
        class_name_index = pool.find_or_add_utf8(instance_name.c_str());
    }
    auto const class_index = pool.find_or_add_class(class_name_index);
    auto const method_name_index = pool.find_or_add_utf8(method->name().c_str());
    auto const signature_index = pool.find_or_add_utf8(method->signature().c_str());
    auto const name_and_type = pool.find_or_add_name_and_type(method_name_index, signature_index);
    auto const call_reference = pool.find_or_add_virtual_method_reference(class_index, name_and_type);
    auto const initializer_name_index = pool.find_or_add_utf8("<init>");
    auto const void_signature_index = pool.find_or_add_utf8("()V");
    auto const initializer_name_and_type = pool.find_or_add_name_and_type(initializer_name_index, void_signature_index);
    auto const initializer_reference = pool.find_or_add_special_method_reference(class_index, initializer_name_and_type);
    auto* const code_begin = synthetic_method->allocate_code(SYNTHETIC_CODE_SIZE);
    auto* position = code_begin;
    *position++ = NATIVE_INTERNAL_OPCODE;
    position = write_byte(position, INITIALIZE_STRING_CLASS_INTRINSIC);
    *position++ = NEW_OBJECT_OPCODE;
    position = write_short(position, class_index);
    *position++ = DUPLICATE_OPCODE;
    *position++ = INVOKE_SPECIAL_OPCODE;
    position = write_short(position, initializer_reference);
    *position++ = INVOKE_VIRTUAL_OPCODE;
    position = write_short(position, call_reference);
    *position++ = NATIVE_INTERNAL_OPCODE;
    position = write_byte(position, YIELD_INTRINSIC);
    ASSERT(position == code_begin + SYNTHETIC_CODE_SIZE);
    synthetic_class->add_method(std::move(created_method));
    synthetic_class->link_hierarchy(machine);
    synthetic_class->link(this);
    start_call(synthetic_method);
}

void VMState::start_static_call(MethodReference const* method) {
    auto* const machine = virtual_machine;
    machine->link_and_install();
    if (synthetic_class != nullptr && call_mode == CallMode::static_call &&
        cached_class_name.equals(instance_class_name) && cached_method.key == method->key) {
        start_call(synthetic_method);
        return;
    }
    auto* const instance_class = machine->find_class(this, &instance_class_name, 1);
    auto const* const target_method = instance_class->find_method(method);
    if (target_method == nullptr || (target_method->flags & (public_flag | static_flag)) != (public_flag | static_flag)) {
        std::string message("NoSuchMethodError: ");
        auto const instance_name = instance_class_name.to_string();
        message.append(method->description(instance_name, public_flag | static_flag));
        throw_runtime_exception_with_text(this, nullptr, message);
    }
    synthetic_class.reset();
    synthetic_method = nullptr;
    call_mode = CallMode::static_call;
    cached_class_name.assign(instance_class_name);
    cached_method = *method;
    cached_instance_handle = 0;
    call_instance_cached = false;
    {
        FilePath source_file;
        synthetic_class = std::make_unique<VMClass>(0, 0, 1, source_file.text);
    }
    std::vector<std::int32_t> const no_lines;
    auto created_method =
        std::make_unique<RuntimeMethod>(synthetic_class.get(), "", "()V", static_synthetic_method_flags, &no_lines);
    synthetic_method = created_method.get();
    synthetic_method->maximum_stack_words = SYNTHETIC_MAXIMUM_STACK_WORDS;
    auto& pool = synthetic_class->constant_pool;
    std::uint16_t class_name_index;
    {
        auto const instance_name = instance_class_name.to_string();
        class_name_index = pool.find_or_add_utf8(instance_name.c_str());
    }
    auto const class_index = pool.find_or_add_class(class_name_index);
    auto const method_name_index = pool.find_or_add_utf8(method->name().c_str());
    auto const signature_index = pool.find_or_add_utf8(method->signature().c_str());
    auto const name_and_type = pool.find_or_add_name_and_type(method_name_index, signature_index);
    auto const call_reference = pool.find_or_add_static_method_reference(class_index, name_and_type);
    auto* const code_begin = synthetic_method->allocate_code(STATIC_SYNTHETIC_CODE_SIZE);
    auto* position = code_begin;
    *position++ = NATIVE_INTERNAL_OPCODE;
    position = write_byte(position, INITIALIZE_STRING_CLASS_INTRINSIC);
    *position++ = INVOKE_STATIC_OPCODE;
    position = write_short(position, call_reference);
    *position++ = NATIVE_INTERNAL_OPCODE;
    position = write_byte(position, YIELD_INTRINSIC);
    ASSERT(position == code_begin + STATIC_SYNTHETIC_CODE_SIZE);
    synthetic_class->add_method(std::move(created_method));
    synthetic_class->link_hierarchy(machine);
    synthetic_class->link(this);
    start_call(synthetic_method);
}

void VMState::start_instance_call(ProtectedReference const& instance, ClassName const* class_name, MethodReference const* method, bool cache_call) {
    auto* const machine = virtual_machine;
    machine->link_and_install();
    if (instance.virtual_machine != virtual_machine) {
        throw_runtime_exception(this, instruction_pointer, "executeVirtualMember: invalid handle");
    }
    if (synthetic_class != nullptr && call_mode == CallMode::cached_instance_call && cached_class_name.equals(*class_name) &&
        cached_method.key == method->key && cached_instance_handle == instance.handle &&
        call_instance_cached == cache_call) {
        start_call(synthetic_method);
        return;
    }
    if (instance.handle == 0) {
        throw_runtime_exception(this, instruction_pointer, "executeVirtualMember: handle must not be null");
    }
    auto const* const instance_class = load_value<VMClass const*>(objects[instance.handle]);
    if (!instance_class->derives_from_name(*class_name)) {
        auto instance_name = instance_class->name;
        slashes_to_dots(instance_name);
        std::string message(instance_name);
        message.append(" is not an instance of ");
        {
            auto required_name = class_name->to_string();
            instance_name = std::move(required_name);
        }
        slashes_to_dots(instance_name);
        message.append(instance_name);
        throw_runtime_exception_with_text(this, instruction_pointer, message);
    }
    auto* const found_class = machine->find_class(this, class_name, 1);
    auto const* const target_method = found_class->find_method(method);
    auto callable = false;
    if (target_method != nullptr) {
        callable = (target_method->flags & static_flag) == 0 && ((target_method->flags & public_flag) != 0 || cache_call);
    }
    if (method->signature() != "()V") {
        throw_runtime_exception(this, instruction_pointer, "Method must be ()V");
    }
    if (!callable) {
        std::string message("NoSuchMethodError: ");
        auto const instance_name = class_name->to_string();
        message.append(method->description(instance_name, public_flag));
        throw_runtime_exception_with_text(this, instruction_pointer, message);
    }
    synthetic_class.reset();
    synthetic_method = nullptr;
    call_mode = CallMode::cached_instance_call;
    cached_class_name.assign(*class_name);
    cached_method = *method;
    cached_instance_handle = instance.handle;
    call_instance_cached = cache_call;
    {
        FilePath source_file;
        synthetic_class = std::make_unique<VMClass>(0, 0, 1, source_file.text);
    }
    std::vector<std::int32_t> const no_lines;
    auto created_method = std::make_unique<RuntimeMethod>(synthetic_class.get(), "", "()V", synthetic_method_flags, &no_lines);
    synthetic_method = created_method.get();
    synthetic_method->maximum_stack_words = SYNTHETIC_MAXIMUM_STACK_WORDS;
    auto& pool = synthetic_class->constant_pool;
    std::uint16_t class_name_index;
    {
        auto const required_name = class_name->to_string();
        class_name_index = pool.find_or_add_utf8(required_name.c_str());
    }
    auto const class_index = pool.find_or_add_class(class_name_index);
    auto const method_name_index = pool.find_or_add_utf8(method->name().c_str());
    auto const signature_index = pool.find_or_add_utf8(method->signature().c_str());
    auto const name_and_type = pool.find_or_add_name_and_type(method_name_index, signature_index);
    auto const call_reference = pool.find_or_add_virtual_method_reference(class_index, name_and_type);
    auto* const code_begin = synthetic_method->allocate_code(SYNTHETIC_INSTANCE_CODE_SIZE);
    auto* position = code_begin;
    *position++ = NATIVE_INTERNAL_OPCODE;
    position = write_byte(position, 2);
    store_value(position, instance.handle);
    position += sizeof(std::uint32_t);
    *position++ = INVOKE_VIRTUAL_OPCODE;
    position = write_short(position, call_reference);
    *position++ = NATIVE_INTERNAL_OPCODE;
    position = write_byte(position, YIELD_INTRINSIC);
    ASSERT(position == code_begin + SYNTHETIC_INSTANCE_CODE_SIZE);
    synthetic_class->add_method(std::move(created_method));
    synthetic_class->link_hierarchy(machine);
    synthetic_class->link(this);
    start_call(synthetic_method);
}

std::uint8_t* VMState::write_byte(std::uint8_t* position, std::uint32_t value) {
    *position = static_cast<std::uint8_t>(value);
    return position + 1;
}

std::uint8_t* VMState::write_short(std::uint8_t* position, std::uint32_t value) {
    auto const narrowed = static_cast<std::uint16_t>(value);
    store_value(position, narrowed);
    return position + sizeof(narrowed);
}

RuntimeMethod::RuntimeMethod(VMClass const* owning_class, char const* method_name, char const* method_signature, std::uint32_t method_flags,
                             std::vector<std::int32_t> const* lines)
    : invoke(&invoke_bytecode_method), flags(method_flags),
      frame_words(static_cast<std::uint32_t>(parse_method_signature((method_flags & static_flag) == 0, method_signature, nullptr, nullptr, nullptr))),
      virtual_index(0xffffffff), owner(owning_class), reference(method_name, method_signature), line_table(*lines) {}

void VMState::reset() {
    stack_words = {};
    stack_base = nullptr;
    stack_capacity = 0;
    type_words = {};
    type_stack_base = nullptr;
    interpreter_depth = 0;
    auto* const empty_top = reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(stack_base) - sizeof(std::uint32_t));
    instruction_pointer = nullptr;
    method = nullptr;
    constant_pool = nullptr;
    frame = nullptr;
    type_frame = nullptr;
    stack_top = empty_top;
    frames.clear();
    yield_instruction_pointer = nullptr;
    native_method = nullptr;
    allows_garbage_collection = true;
    active = false;
    yielded = false;
    yield_parameters = {0, 0};
    if (first_mode_blocked != 0) {
        if (virtual_machine != nullptr) {
            std::atomic_ref{virtual_machine->first_mode_count}.fetch_sub(1, std::memory_order_acq_rel);
        }
        first_mode_blocked = 0;
    }
    if (second_mode_blocked != 0) {
        if (virtual_machine != nullptr) {
            std::atomic_ref{virtual_machine->second_mode_count}.fetch_sub(1, std::memory_order_acq_rel);
            std::atomic_ref{virtual_machine->third_mode_count}.fetch_add(1, std::memory_order_acq_rel);
        }
        second_mode_blocked = 0;
    }
}

void VMState::start_call(RuntimeMethod const* started) {
    reset();
    interpreter_depth = 0;
    active = true;
    auto const frame_offset = static_cast<std::uint32_t>(static_cast<std::uint64_t>(frame - stack_base));
    push_call_frame(instruction_pointer, frame_offset);
    enter_method(started);
}

void VMState::begin_call(ClassName const* class_name, MethodReference const* method) {
    if (virtual_machine == nullptr || active) {
        return;
    }
    catching_runtime_exception([&] { start_synthetic_call(class_name, method); },
                               [&](VMRuntimeException& exception) { virtual_machine->report_exception(this, exception); });
}

void VMState::begin_call(MethodReference const* method) {
    if (active) {
        return;
    }
    catching_runtime_exception([&] { start_static_call(method); },
                               [&](VMRuntimeException& exception) { virtual_machine->report_exception(this, exception); });
}

void VMState::begin_call(ProtectedReference const& instance, ClassName const* class_name, MethodReference const* method, bool cache_call) {
    if (virtual_machine == nullptr || active) {
        return;
    }
    catching_runtime_exception([&] { start_instance_call(instance, class_name, method, cache_call); },
                               [&](VMRuntimeException& exception) { virtual_machine->report_exception(this, exception); });
}

}
