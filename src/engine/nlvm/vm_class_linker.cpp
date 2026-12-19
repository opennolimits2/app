#include "engine/allege.hpp"
#include "engine/nlvm/class_name_constant.hpp"
#include "engine/nlvm/name_and_type_constant.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/utf8_constant.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace engine::nlvm {
namespace {
constexpr std::uint8_t LOAD_THIS_OPCODE = 0x2a;
constexpr std::uint8_t INVOKE_SPECIAL_OPCODE = 0xb7;
constexpr std::uint8_t GET_FIELD_OPCODE = 0xb4;
}

bool RuntimeMethod::is_field_getter_code(std::uint8_t return_opcode_value) const {
    if (code_size() != 5) {
        return false;
    }
    if (code[0] != LOAD_THIS_OPCODE || code[1] != GET_FIELD_OPCODE) {
        return false;
    }
    return code[4] == return_opcode_value;
}

template <typename Constant>
Constant const* VMClass::constant_at(std::uint16_t index) const {
    return static_cast<Constant const*>(constant_pool.entries[index].get());
}

bool VMClass::calls_trivial_super_constructor(RuntimeMethod const& method) const {
    if (method.code_size() < 5) {
        return false;
    }
    if (method.code[0] != LOAD_THIS_OPCODE || method.code[1] != INVOKE_SPECIAL_OPCODE) {
        return false;
    }
    auto const index = load_value<std::uint16_t>(method.code + 2);
    auto const* const reference = constant_with_tag<MethodReferenceConstant>(index, ConstantPoolTag::method);
    if (reference == nullptr || !reference->special_call) {
        return false;
    }
    auto const* const class_constant = constant_with_tag<ClassNameConstant>(reference->class_index, ConstantPoolTag::class_reference);
    if (class_constant == nullptr) {
        return false;
    }
    auto const* const class_name = constant_with_tag<Utf8Constant>(class_constant->name_index, ConstantPoolTag::utf8);
    if (class_name == nullptr) {
        return false;
    }
    if (class_name->text != superclass->name) {
        return false;
    }
    auto const* const name_and_type = constant_with_tag<NameAndTypeConstant>(reference->name_and_type_index, ConstantPoolTag::name_and_type);
    if (name_and_type == nullptr) {
        return false;
    }
    auto const* const name_constant = constant_with_tag<Utf8Constant>(name_and_type->name_index, ConstantPoolTag::utf8);
    if (name_constant == nullptr) {
        return false;
    }
    if (!string_equals(name_constant->text, "<init>")) {
        return false;
    }
    auto const* const descriptor = constant_with_tag<Utf8Constant>(name_and_type->descriptor_index, ConstantPoolTag::utf8);
    if (descriptor == nullptr) {
        return false;
    }
    return string_equals(descriptor->text, "()V");
}

void VMClass::install_field_getter(VirtualMachine* virtual_machine, RuntimeMethod* method, MethodInvoker handler) {
    auto const index = load_value<std::uint16_t>(method->code + 2);
    auto const* const field_reference = constant_at<InstanceFieldReferenceConstant>(index);
    auto const* const class_constant = constant_at<ClassNameConstant>(field_reference->class_index);
    auto const* const checked_class_constant = class_constant->tag == ConstantPoolTag::class_reference ? class_constant : nullptr;
    auto const* const class_name_constant = constant_with_tag<Utf8Constant>(checked_class_constant->name_index, ConstantPoolTag::utf8);
    if (class_name_constant == nullptr) {
        Tools::intern_error("getfield: invalid class name index");
    }
    VMClass* owner;
    {
        ClassName const class_name(class_name_constant->text, false);
        owner = virtual_machine->find_class(nullptr, &class_name, 0);
    }
    if (owner != this) {
        return;
    }
    auto const* const name_and_type = constant_with_tag<NameAndTypeConstant>(field_reference->name_and_type_index, ConstantPoolTag::name_and_type);
    if (name_and_type == nullptr) {
        Tools::intern_error("MethodOptimizer: invalid field name and type index");
    }
    auto const* const name_constant = constant_with_tag<Utf8Constant>(name_and_type->name_index, ConstantPoolTag::utf8);
    if (name_constant == nullptr) {
        Tools::intern_error("MethodOptimizer: invalid field name index");
    }
    auto const* const descriptor = constant_with_tag<Utf8Constant>(name_and_type->descriptor_index, ConstantPoolTag::utf8);
    if (descriptor == nullptr) {
        Tools::intern_error("MethodOptimizer: invalid field descriptor index");
    }
    FieldReference reference(name_constant->text, descriptor->text);
    auto const* const record = find_field(nullptr, &reference, 0);
    if (record == nullptr) {
        Tools::intern_error("MethodOptimizer: invalid instance field");
    }
    method->invoke = handler;
    method->field_word = record->word;
}
}
