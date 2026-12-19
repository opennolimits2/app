#include "engine/nlvm/vm_state.hpp"

#include "engine/nlvm/class_name_constant.hpp"
#include "engine/nlvm/name_and_type_constant.hpp"
#include "engine/nlvm/utf8_constant.hpp"
#include "engine/nlvm/vm_class.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>

namespace engine::nlvm {
namespace {
constexpr std::uint32_t static_access_flag = 8;
constexpr std::int32_t MANDATORY = 1;

}

template <typename Constant>
Constant& VMClass::runtime_constant_at(std::uint16_t index) {
    return std::get<Constant>(runtime_constants[index]);
}

VMClass* VMClass::referenced_class(std::uint16_t class_index) {
    return runtime_constant_at<ClassConstant>(class_index).target;
}

void VMClass::resolve_class_constants(VMState* state) {
    auto const count = constant_pool.entries.size();
    for (std::size_t position = 0; position < count; ++position) {
        auto const index = static_cast<std::uint16_t>(position);
        auto const* const constant = constant_pool.entries[index].get();
        if (constant == nullptr || constant->tag != ConstantPoolTag::class_reference) {
            continue;
        }
        auto const* const name_constant =
            constant_with_tag<Utf8Constant>(static_cast<ClassNameConstant const*>(constant)->name_index, ConstantPoolTag::utf8);
        if (name_constant == nullptr) {
            throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize: invalid class name index");
        }
        auto* const virtual_machine = state->virtual_machine;
        VMClass* target;
        {
            ClassName const class_name(name_constant->text, false);
            target = virtual_machine->find_class(state, &class_name, MANDATORY);
        }
        std::int32_t dimensions = 0;
        for (auto const* text = name_constant->text.c_str(); *text == '['; ++text) {
            ++dimensions;
        }
        auto& slot = runtime_constant_at<ClassConstant>(index);
        slot.target = target;
        slot.dimensions = dimensions;
    }
}

void VMClass::link_instance_field(VMState* state, InstanceFieldReferenceConstant const* constant, std::uint16_t index) {
    auto& slot = runtime_constant_at<InstanceFieldConstant>(index);
    auto* const target = referenced_class(constant->class_index);
    if (!target->finished_loading) {
        throw_runtime_exception(state, nullptr, "InternalError: linkInstanceField: class not loaded");
    }
    auto const* const name_and_type = constant_with_tag<NameAndTypeConstant>(constant->name_and_type_index, ConstantPoolTag::name_and_type);
    auto const* const name_constant = constant_with_tag<Utf8Constant>(name_and_type->name_index, ConstantPoolTag::utf8);
    if (name_constant == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkInstanceField: invalid field name index");
    }
    auto const* const descriptor_constant = constant_with_tag<Utf8Constant>(name_and_type->descriptor_index, ConstantPoolTag::utf8);
    if (descriptor_constant == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkInstanceField: invalid field descriptor index");
    }
    FieldReference reference(name_constant->text, descriptor_constant->text);
    auto const* const record = target->find_field(state, &reference, MANDATORY);
    if ((record->access_flags & static_access_flag) != 0) {
        throw_runtime_exception(state, nullptr, "InternalError: linkInstanceField: field is static");
    }
    slot.type = record->type;
    slot.word = record->word;
}

void VMClass::link_static_field(VMState* state, StaticFieldReferenceConstant const* constant, std::uint16_t index) {
    auto& slot = runtime_constant_at<StaticFieldConstant>(index);
    auto* const target = referenced_class(constant->class_index);
    if (!target->finished_loading) {
        throw_runtime_exception(state, nullptr, "InternalError: linkStaticField: class not loaded");
    }
    auto const* const name_and_type = constant_with_tag<NameAndTypeConstant>(constant->name_and_type_index, ConstantPoolTag::name_and_type);
    auto const* const name_constant = constant_with_tag<Utf8Constant>(name_and_type->name_index, ConstantPoolTag::utf8);
    auto const* const descriptor_constant = constant_with_tag<Utf8Constant>(name_and_type->descriptor_index, ConstantPoolTag::utf8);
    FieldReference reference(name_constant->text, descriptor_constant->text);
    auto const* const record = target->find_static_field(state, &reference, MANDATORY);
    slot.owner = target;
    slot.storage = target->static_words.data() + record->word;
    slot.type = record->type;
}

void VMClass::link_static_method(VMState* state, StaticMethodReferenceConstant const* constant, std::uint16_t index) {
    auto& slot = runtime_constant_at<StaticMethodConstant>(index);
    auto const* const class_constant = constant_with_tag<ClassNameConstant>(constant->class_index, ConstantPoolTag::class_reference);
    auto const* const class_name_constant = constant_with_tag<Utf8Constant>(class_constant->name_index, ConstantPoolTag::utf8);
    if (class_name_constant == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokestatic): invalid class name index");
    }
    auto* const virtual_machine = state->virtual_machine;
    VMClass* target;
    {
        ClassName const class_name(class_name_constant->text, false);
        target = virtual_machine->find_class(state, &class_name, MANDATORY);
    }
    auto const* const name_and_type = constant_with_tag<NameAndTypeConstant>(constant->name_and_type_index, ConstantPoolTag::name_and_type);
    if (name_and_type == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokestatic): invalid name and type index");
    }
    auto const* const name_constant = constant_with_tag<Utf8Constant>(name_and_type->name_index, ConstantPoolTag::utf8);
    if (name_constant == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokestatic): invalid name and type index");
    }
    auto const* const descriptor_constant = constant_with_tag<Utf8Constant>(name_and_type->descriptor_index, ConstantPoolTag::utf8);
    if (descriptor_constant == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokestatic): invalid name and type index");
    }
    MethodReference const reference(name_constant->text, descriptor_constant->text);
    auto const* const method = target->find_declared_method(&reference);
    if (method == nullptr) {
        std::string message("NoSuchMethodError: ");
        message.append(reference.description(target->name, static_access_flag));
        throw_runtime_exception_with_text(state, nullptr, message);
    }
    if ((method->flags & static_access_flag) == 0) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokestatic): method is not static");
    }
    slot.method = method;
    slot.owner = target;
}

void VMClass::link_method(VMState* state, MethodReferenceConstant const* constant, std::uint16_t index) {
    auto& slot = runtime_constant_at<VirtualMethodConstant>(index);
    auto const* const name_and_type = constant_with_tag<NameAndTypeConstant>(constant->name_and_type_index, ConstantPoolTag::name_and_type);
    if (name_and_type == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invoke this call): invalid name and type index");
    }
    auto const* const name_constant = constant_with_tag<Utf8Constant>(name_and_type->name_index, ConstantPoolTag::utf8);
    if (name_constant == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invoke this call): invalid name and type index");
    }
    auto const* const descriptor_constant = constant_with_tag<Utf8Constant>(name_and_type->descriptor_index, ConstantPoolTag::utf8);
    if (descriptor_constant == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invoke this call): invalid name and type index");
    }
    MethodReference const reference(name_constant->text, descriptor_constant->text);
    auto const* const target = referenced_class(constant->class_index);
    if (!target->finished_loading) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invoke this call): class not loaded");
    }
    if (constant->special_call) {
        auto const* const method = target->find_declared_method(&reference);
        if (method == nullptr) {
            std::string message("NoSuchMethodError: ");
            message.append(reference.description(target->name, 0));
            throw_runtime_exception_with_text(state, nullptr, message);
        }
        if ((method->flags & static_access_flag) != 0) {
            throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokespecial): method is static");
        }
        if (method->frame_words - 1 != slot.argument_words) {
            throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokespecial): method differs with descriptor");
        }
        slot.method = method;
    }
    if (!constant->virtual_call) {
        return;
    }
    for (auto const* search = target; search != nullptr; search = search->superclass) {
        if (auto const* const found = search->find_declared_method(&reference); found != nullptr) {
            slot.virtual_index = found->virtual_index;
            return;
        }
    }
    throw_runtime_exception(state, nullptr, abstract_method_error_name());
}

void VMClass::link_interface_method(VMState* state, InterfaceMethodReferenceConstant const* constant, std::uint16_t index) {
    auto& slot = runtime_constant_at<InterfaceMethodConstant>(index);
    auto const* const interface = referenced_class(constant->class_index);
    if (!interface->finished_loading) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokevirtual): class not loaded");
    }
    slot.interface = interface;
    auto const* const name_and_type = constant_with_tag<NameAndTypeConstant>(constant->name_and_type_index, ConstantPoolTag::name_and_type);
    if (name_and_type == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokevirtual): invalid name and type index");
    }
    auto const* const name_constant = constant_with_tag<Utf8Constant>(name_and_type->name_index, ConstantPoolTag::utf8);
    if (name_constant == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokevirtual): invalid name and type index");
    }
    auto const* const descriptor_constant = constant_with_tag<Utf8Constant>(name_and_type->descriptor_index, ConstantPoolTag::utf8);
    if (descriptor_constant == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokevirtual): invalid name and type index");
    }
    MethodReference const reference(name_constant->text, descriptor_constant->text);
    RuntimeMethod const* method = nullptr;
    for (auto const* search = interface; search != nullptr; search = search->superclass) {
        method = search->find_declared_method(&reference);
        if (method != nullptr) {
            break;
        }
    }
    if (method == nullptr) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokevirtual): method not found in interface");
    }
    InterfaceMethodTable const* table = nullptr;
    for (auto const& candidate : interface->interface_method_tables) {
        if (candidate.interface == interface) {
            table = &candidate;
            break;
        }
    }
    if (table == nullptr || table->methods.empty()) {
        throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokevirtual): method not found in vtable");
    }
    std::uint32_t method_index = 0;
    for (auto const* entry : table->methods) {
        if (entry == method) {
            slot.method_index = method_index;
            return;
        }
        ++method_index;
    }
    throw_runtime_exception(state, nullptr, "InternalError: linkAndStaticInitialize(invokevirtual): method not found in vtable");
}

}
