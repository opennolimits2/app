#include "engine/nlvm/vm_class.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "engine/nlvm/class_name.hpp"
#include "engine/nlvm/constant_pool.hpp"
#include "engine/nlvm/double_constant.hpp"
#include "engine/nlvm/field_reference.hpp"
#include "engine/nlvm/float_constant.hpp"
#include "engine/nlvm/integer_constant.hpp"
#include "engine/nlvm/long_constant.hpp"
#include "engine/nlvm/method_reference.hpp"
#include "engine/nlvm/method_reference_equal.hpp"
#include "engine/nlvm/method_reference_hash.hpp"
#include "engine/nlvm/name_and_type_constant.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/string_constant.hpp"
#include "engine/nlvm/utf8_constant.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/virtual_machine_environment.hpp"
#include "engine/nlvm/vm_built_in_type_array_class.hpp"
#include "engine/nlvm/vm_native_full_run_method.hpp"
#include "engine/nlvm/vm_native_method.hpp"
#include "engine/nlvm/vm_native_method_run_function.hpp"
#include "engine/nlvm/vm_native_stack_run_method.hpp"
#include "engine/nlvm/vm_reference_type_array_class.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace engine::nlvm {
MethodReference& class_initializer_method() {
    static MethodReference method("<clinit>", "()V");
    return method;
}

bool VMClass::derives_from_name(ClassName const& class_name) const {
    auto const* current = this;
    do {
        if (class_name.equals_string(current->name)) {
            return true;
        }
        current = current->superclass;
    } while (current != nullptr);
    return false;
}

void VMClass::add_method(std::unique_ptr<RuntimeMethod> method) {
    auto const& reference = method->reference;
    methods.try_emplace(reference, std::move(method));
}

bool VMClass::derives_from(VMClass const* other) const {
    for (auto const* current = this; current != nullptr; current = current->superclass) {
        if (current == other) {
            return true;
        }
    }
    return false;
}

bool VMClass::implements(VMClass const* interface) const {
    auto const* current = this;
    do {
        for (auto const* candidate : current->interfaces) {
            do {
                if (candidate == interface) {
                    return true;
                }
                candidate = candidate->superclass;
            } while (candidate != nullptr);
        }
        current = current->superclass;
    } while (current != nullptr);
    return false;
}

RuntimeMethod const* VMClass::find_method(MethodReference const* reference) const {
    for (auto const* current = this; current != nullptr; current = current->superclass) {
        if (auto const* method = current->find_declared_method(reference); method != nullptr) {
            return method;
        }
    }
    return nullptr;
}

RuntimeMethod const* VMClass::find_declared_method(MethodReference const* reference) const {
    auto const found = methods.find(*reference);
    if (found == methods.end()) {
        return nullptr;
    }
    return found->second.get();
}

RuntimeMethod const* VMClass::pending_static_initializer(VMState* state) const {
    std::int32_t pending = 0;
    for (auto const* current = this; current != nullptr && !current->static_initialized; current = current->superclass) {
        ++pending;
    }
    for (; pending > 0; --pending) {
        auto* top = const_cast<VMClass*>(this);
        for (std::int32_t step = 1; step < pending; ++step) {
            top = const_cast<VMClass*>(top->superclass);
        }
        if (!top->static_initialized) {
            top->link(state);
            if (auto const* initializer = top->find_declared_method(&class_initializer_method()); initializer != nullptr) {
                return initializer;
            }
        }
    }
    return nullptr;
}

VMClass::~VMClass() = default;

VMClass::VMClass(bool interface_flag, std::uint32_t flags, bool system_class_flag, std::string const& source_file_path)
    : access_flags(flags), system_class(system_class_flag), is_interface(interface_flag), source_file(source_file_path) {
    constant_pool.entries.emplace_back();
    methods.max_load_factor(0.7f);
}

VMArrayClass* VMClass::as_array_class() {
    return nullptr;
}

VMBuiltInTypeArrayClass* VMClass::as_built_in_type_array_class() {
    return nullptr;
}

VMReferenceTypeArrayClass* VMClass::as_reference_type_array_class() {
    return nullptr;
}

std::uint32_t VMClass::object_words(void const*) const {
    return instance_word_count;
}

std::uint64_t VMClass::reference_count(std::uint32_t const* object) const {
    std::uint64_t count = instance_reference_words.size();
    if (superclass != nullptr) {
        count += superclass->reference_count(object);
    }
    return count;
}

std::uint32_t VMClass::reference_at(std::uint32_t const* object, std::uint64_t index) const {
    if (instance_reference_words.size() <= index) {
        return superclass->reference_at(object, index - instance_reference_words.size());
    }
    return object[instance_reference_words[index]];
}

void VMClass::set_name(std::string const& fully_qualified_name) {
    ASSERT(!fully_qualified_name.empty());
    name = fully_qualified_name;
}

void VMClass::set_superclass_name(std::string const& value) {
    superclass_name = value;
}

void VMClass::set_fields(std::vector<FieldRecord> const& statics, std::vector<FieldRecord> const& instances) {
    static_fields = statics;
    instance_fields = instances;
}

void VMClass::link(VMState* state) {
    static_initialized = true;
    if (constant_pool.entries.empty()) {
        return;
    }
    resolve_class_constants(state);
    auto const count = constant_pool.entries.size();
    for (std::size_t position = 0; position < count; ++position) {
        auto const index = static_cast<std::uint16_t>(position);
        auto const* const constant = constant_pool.entries[index].get();
        if (constant == nullptr) {
            continue;
        }
        switch (constant->tag) {
            case ConstantPoolTag::instance_field:
                link_instance_field(state, static_cast<InstanceFieldReferenceConstant const*>(constant), index);
                break;
            case ConstantPoolTag::method:
                link_method(state, static_cast<MethodReferenceConstant const*>(constant), index);
                break;
            case ConstantPoolTag::interface_method:
                link_interface_method(state, static_cast<InterfaceMethodReferenceConstant const*>(constant), index);
                break;
            case ConstantPoolTag::static_method:
                link_static_method(state, static_cast<StaticMethodReferenceConstant const*>(constant), index);
                break;
            case ConstantPoolTag::static_field:
                link_static_field(state, static_cast<StaticFieldReferenceConstant const*>(constant), index);
                break;
            default:
                break;
        }
    }
}

namespace {
constexpr std::uint32_t static_access_flag = 0x8;

constexpr std::uint32_t native_access_flag = 0x100;

constexpr std::uint32_t abstract_access_flag = 0x400;

constexpr std::uint32_t abstract_or_static_access_flags = 0x408;

constexpr std::uint32_t abstract_class_flag = 0x400;

constexpr std::int32_t NO_VIRTUAL_INDEX = -1;

constexpr std::uint8_t RETURN_OPCODE = 0xb1;

constexpr std::uint8_t INTEGER_CONSTANT_ONE_OPCODE = 0x4;

constexpr std::uint8_t INTEGER_CONSTANT_ZERO_OPCODE = 0x3;

constexpr std::uint8_t INTEGER_RETURN_OPCODE = 0xac;

constexpr std::uint8_t FLOAT_RETURN_OPCODE = 0xae;

constexpr std::uint8_t DOUBLE_RETURN_OPCODE = 0xaf;

constexpr std::uint8_t REFERENCE_RETURN_OPCODE = 0xb0;

void replace_code_with_return(RuntimeMethod* method) {
    if (method->code != nullptr && method->code != method->inline_code.data()) {
        free_aligned_elements(method->code);
    }
    method->code = nullptr;
    method->code_end = nullptr;
    method->code = method->inline_code.data();
    method->code_end = method->inline_code.data() + 1;
    *method->code = RETURN_OPCODE;
}
}

void VMClass::mark_trivial_object_constructor() {
    for (auto const& [key, method] : methods) {
        if (!string_equals(method->reference.name(), "<init>")) {
            continue;
        }
        if (!method->signature_is("()V")) {
            continue;
        }
        if ((method->flags & static_access_flag) != 0) {
            continue;
        }
        if (method->code_size() != 1) {
            continue;
        }
        if (method->code[0] != RETURN_OPCODE) {
            continue;
        }
        trailing_flag = true;
    }
}

void VMClass::mark_trivial_derived_constructor() {
    for (auto const& [key, method] : methods) {
        if (!string_equals(method->reference.name(), "<init>")) {
            continue;
        }
        if ((method->flags & static_access_flag) != 0) {
            continue;
        }
        if (!calls_trivial_super_constructor(*method)) {
            continue;
        }
        if (method->code[4] != RETURN_OPCODE) {
            continue;
        }
        replace_code_with_return(method.get());
        if (method->signature_is("()V")) {
            trailing_flag = true;
        }
    }
}

bool VMClass::within_pool(std::uint16_t index) const {
    return index < constant_pool.entries.size();
}

void VMClass::require_class_constant(std::uint16_t index) const {
    if (!within_pool(index)) {
        Tools::intern_error("invalid class index");
    }
    auto const* const constant = constant_pool.entries[index].get();
    if (constant == nullptr) {
        Tools::intern_error("invalid class index");
    }
    if (constant->tag != ConstantPoolTag::class_reference) {
        Tools::intern_error("invalid class index");
    }
}

bool VMClass::valid_method_reference(std::uint16_t name_and_type_index, MethodReference* reference) const {
    auto const* const name_and_type = constant_with_tag<NameAndTypeConstant>(name_and_type_index, ConstantPoolTag::name_and_type);
    if (name_and_type == nullptr) {
        return false;
    }
    auto const* const name_constant = constant_with_tag<Utf8Constant>(name_and_type->name_index, ConstantPoolTag::utf8);
    if (name_constant == nullptr) {
        return false;
    }
    auto const* const descriptor = constant_with_tag<Utf8Constant>(name_and_type->descriptor_index, ConstantPoolTag::utf8);
    if (descriptor == nullptr) {
        return false;
    }
    if (reference != nullptr) {
        *reference = MethodReference(name_constant->text, descriptor->text);
    }
    return true;
}

void VMClass::install_native_method(VirtualMachine* virtual_machine, RuntimeMethod* method) {
    auto const* const registry = virtual_machine->environment.get();
    auto const method_name = method->reference.name();
    auto const signature = method->reference.signature();
    auto* const entry = registry->find(name.c_str(), method_name.c_str(), signature.c_str(), method->flags);
    if (entry == nullptr) {
        std::string message("UnsatisfiedLinkError: Native method not implemented: ");
        message.append(method->reference.description(name, method->flags));
        throw_runtime_exception_with_text(nullptr, nullptr, message);
    }
    if (auto* const stack_run = entry->as_stack_run_method(); stack_run != nullptr) {
        method->invoke = &invoke_native_full_run_method;
        method->stack_run_method = stack_run;
        entry->linked = true;
        return;
    }
    if (auto* const full_run = entry->as_full_run_method(); full_run != nullptr) {
        method->invoke = &invoke_native_full_run_method_in_frame;
        method->full_run_method = full_run;
        method->maximum_stack_words = full_run->stack_words;
        entry->linked = true;
        return;
    }
    auto const* const descriptor = entry->as_run_function();
    ASSERT(descriptor != nullptr);
    ASSERT(descriptor->invoke != nullptr);
    if (descriptor->call_flag != nullptr) {
        descriptor->call_flag->used = 1;
    }
    method->invoke = descriptor->invoke;
    method->native_data = descriptor->native_data;
    method->native_function = descriptor->native_function;
    if (descriptor->has_stack_words) {
        method->maximum_stack_words = descriptor->stack_words;
    }
    entry->linked = true;
}

void VMClass::optimize_bytecode_method(VirtualMachine* virtual_machine, RuntimeMethod* method) {
    auto const size = method->code_size();
    auto const is_static = (method->flags & static_access_flag) != 0;
    if (!is_static && size == 1 && method->code[0] == RETURN_OPCODE && method->signature_is("()V")) {
        method->invoke = &trivial_receiver_method;
        return;
    }
    if (is_static && size == 1 && method->code[0] == RETURN_OPCODE && method->signature_is("()V")) {
        return;
    }
    if (!is_static && size == 1 && method->code[0] == RETURN_OPCODE && method->signature_is("(F)V")) {
        method->invoke = &trivial_receiver_and_argument_method;
        return;
    }
    if (!is_static && size == 2) {
        if (method->code[0] == INTEGER_CONSTANT_ONE_OPCODE && method->code[1] == INTEGER_RETURN_OPCODE && method->signature_is("()Z")) {
            method->invoke = &trivial_true_method;
            return;
        }
        if (method->code[0] == INTEGER_CONSTANT_ZERO_OPCODE && method->code[1] == INTEGER_RETURN_OPCODE && method->signature_is("()Z")) {
            method->invoke = &trivial_false_method;
            return;
        }
    }
    if (is_static) {
        return;
    }
    if (method->signature_is("()F") && method->is_field_getter_code(FLOAT_RETURN_OPCODE)) {
        install_field_getter(virtual_machine, method, &trivial_word_getter);
        return;
    }
    if (method->signature_is("()D") && method->is_field_getter_code(DOUBLE_RETURN_OPCODE)) {
        return;
    }
    auto const word_signature = method->signature_is("()I") || method->signature_is("()Z") || method->signature_is("()C") ||
                                method->signature_is("()S");
    if (word_signature && method->is_field_getter_code(INTEGER_RETURN_OPCODE)) {
        install_field_getter(virtual_machine, method, &trivial_word_getter);
        return;
    }
    auto const reference_signature = starts_with(method->reference.signature().c_str(), "()L");
    if (reference_signature && method->is_field_getter_code(REFERENCE_RETURN_OPCODE)) {
        install_field_getter(virtual_machine, method, &trivial_reference_getter);
        return;
    }
    static_cast<void>(method->signature_is("()L"));
}

void VMClass::link_superclass(VirtualMachine* virtual_machine) {
    if (!superclass_name.empty()) {
        auto* const base = virtual_machine->find_class_by_name(superclass_name);
        if (base == nullptr) {
            std::string dotted(superclass_name);
            slashes_to_dots(dotted);
            std::string message("InternalLinkError: Base class not found: ");
            message.append(dotted);
            throw_runtime_exception_with_text(nullptr, nullptr, message);
        }
        base->link_hierarchy(virtual_machine);
        superclass = base;
        if (base->trailing_flag) {
            mark_trivial_derived_constructor();
        }
        return;
    }
    if (name == "nlvm/lang/Object") {
        mark_trivial_object_constructor();
    }
    superclass = nullptr;
}

void VMClass::link_interfaces(VirtualMachine* virtual_machine) {
    std::vector<VMClass const*> resolved;
    resolved.reserve(interface_names.size());
    for (auto const& interface_name : interface_names) {
        auto* const found = virtual_machine->find_class_by_name(interface_name);
        if (found == nullptr) {
            continue;
        }
        found->link_hierarchy(virtual_machine);
        resolved.push_back(found);
    }
    interfaces = std::move(resolved);
}

void VMClass::build_class_virtual_table() {
    std::vector<RuntimeMethod const*> virtual_table;
    auto const* const base = superclass;
    if (base != nullptr) {
        virtual_table = base->virtual_methods;
    }
    for (auto const& [key, method] : methods) {
        if ((method->flags & static_access_flag) != 0) {
            continue;
        }
        std::int32_t index = NO_VIRTUAL_INDEX;
        for (auto const* search = base; search != nullptr; search = search->superclass) {
            if (auto const* const found = search->find_declared_method(&method->reference); found != nullptr) {
                index = static_cast<std::int32_t>(found->virtual_index);
                break;
            }
        }
        if (index == NO_VIRTUAL_INDEX) {
            auto const size = static_cast<std::int32_t>(virtual_table.size());
            virtual_table.push_back(method.get());
            ASSERT(size != NO_VIRTUAL_INDEX);
            method->virtual_index = static_cast<std::uint32_t>(size);
            continue;
        }
        if (static_cast<std::size_t>(index) >= virtual_table.size()) {
            Tools::intern_error("VMClass: invalid v-table index");
        }
        virtual_table[static_cast<std::size_t>(index)] = method.get();
        method->virtual_index = static_cast<std::uint32_t>(index);
    }
    virtual_methods = std::move(virtual_table);
}

void VMClass::build_interface_virtual_table() {
    auto const* const base = superclass;
    if (base == nullptr) {
        virtual_methods.clear();
        return;
    }
    if (base == this) {
        return;
    }
    virtual_methods = base->virtual_methods;
}

void VMClass::build_interface_tables() {
    auto const* const base = superclass;
    if (base == nullptr) {
        interface_method_tables.clear();
    } else if (base != this) {
        interface_method_tables = base->interface_method_tables;
    }
    InterfaceMethodTable table;
    if (!interface_method_tables.empty()) {
        table = interface_method_tables.back();
    }
    interface_method_tables.push_back(std::move(table));
    interface_method_tables.back().interface = this;
    for (auto const& [key, method] : methods) {
        if ((method->flags & abstract_or_static_access_flags) != abstract_access_flag) {
            continue;
        }
        bool inherited = false;
        for (auto const* search = superclass; search != nullptr; search = search->superclass) {
            if (search->find_declared_method(&method->reference) != nullptr) {
                inherited = true;
                break;
            }
        }
        if (inherited) {
            continue;
        }
        interface_method_tables.back().methods.push_back(method.get());
    }
}

void VMClass::build_class_interface_tables() {
    auto const* const base = superclass;
    if (base == nullptr) {
        interface_method_tables.clear();
    } else if (base != this) {
        interface_method_tables = base->interface_method_tables;
    }
    for (auto const* const interface : interfaces) {
        for (auto const& source : interface->interface_method_tables) {
            bool present = false;
            for (auto const& existing : interface_method_tables) {
                if (existing.interface == source.interface) {
                    present = true;
                    break;
                }
            }
            if (present) {
                continue;
            }
            interface_method_tables.push_back(source);
        }
    }
    for (auto const& [key, method] : methods) {
        if ((method->flags & abstract_or_static_access_flags) != 0) {
            continue;
        }
        for (auto& table : interface_method_tables) {
            for (auto& slot : table.methods) {
                if (slot->reference.key == method->reference.key) {
                    slot = method.get();
                }
            }
        }
    }
}

void VMClass::check_abstract_methods() const {
    for (auto const* const method : virtual_methods) {
        if (method == nullptr || (method->flags & abstract_access_flag) != 0) {
            Tools::intern_error("Non abstract class contains abstract methods in V-table");
        }
    }
    for (auto const& table : interface_method_tables) {
        for (auto const* slot : table.methods) {
            if (slot == nullptr || (slot->flags & abstract_access_flag) != 0) {
                log_warning("Non abstract class %s contains abstract methods in interface V-table!\n", name.c_str());
            }
        }
    }
}

void VMClass::fill_runtime_constants() {
    auto const count = constant_pool.entries.size();
    bool valid = true;
    for (std::size_t position = 0; position < count; ++position) {
        auto const index = static_cast<std::uint16_t>(position);
        auto const* const constant = constant_pool.entries[index].get();
        if (constant == nullptr) {
            continue;
        }
        if (constant->tag < ConstantPoolTag::integer || constant->tag > ConstantPoolTag::static_field) {
            continue;
        }
        auto& slot = runtime_constants[index];
        switch (constant->tag) {
            case ConstantPoolTag::integer:
                slot = ValueConstant{.handler = &push_int_constant,
                                     .value = {static_cast<std::uint32_t>(static_cast<IntegerConstant const*>(constant)->value), 0}};
                break;
            case ConstantPoolTag::float_32:
                slot = ValueConstant{.handler = &push_float_constant,
                                     .value = {std::bit_cast<std::uint32_t>(static_cast<FloatConstant const*>(constant)->value), 0}};
                break;
            case ConstantPoolTag::long_64:
                slot = ValueConstant{.handler = &push_two_word_constant,
                                     .value = std::bit_cast<std::array<std::uint32_t, 2>>(static_cast<LongConstant const*>(constant)->value)};
                break;
            case ConstantPoolTag::double_64:
                slot = ValueConstant{.handler = &push_two_word_constant,
                                     .value = std::bit_cast<std::array<std::uint32_t, 2>>(static_cast<DoubleConstant const*>(constant)->value)};
                break;
            case ConstantPoolTag::class_reference:
                slot = ClassConstant{};
                break;
            case ConstantPoolTag::string: {
                auto& value_slot = slot.emplace<ValueConstant>();
                auto const utf8_index = static_cast<StringConstant const*>(constant)->utf8_index;
                if (!within_pool(utf8_index)) {
                    valid = false;
                    break;
                }
                auto const* const text = constant_pool.entries[utf8_index].get();
                if (text == nullptr || text->tag != ConstantPoolTag::utf8) {
                    valid = false;
                    break;
                }
                value_slot.handler = &push_string_constant;
                break;
            }
            case ConstantPoolTag::instance_field:
                slot = InstanceFieldConstant{.word = 0xffffffff, .type = FieldType::unresolved};
                require_class_constant(static_cast<InstanceFieldReferenceConstant const*>(constant)->class_index);
                break;
            case ConstantPoolTag::method: {
                auto& method_slot = slot.emplace<VirtualMethodConstant>(nullptr, 0xffffffff, 0);
                MethodReference reference;
                if (!valid_method_reference(static_cast<MethodReferenceConstant const*>(constant)->name_and_type_index, &reference)) {
                    valid = false;
                    break;
                }
                method_slot.argument_words = static_cast<std::uint16_t>(reference.frame_words - 1);
                break;
            }
            case ConstantPoolTag::interface_method: {
                auto& method_slot = slot.emplace<InterfaceMethodConstant>(nullptr, 0xffffffff, 0);
                MethodReference reference;
                if (!valid_method_reference(static_cast<InterfaceMethodReferenceConstant const*>(constant)->name_and_type_index, &reference)) {
                    valid = false;
                    break;
                }
                method_slot.argument_words = static_cast<std::uint16_t>(reference.frame_words - 1);
                break;
            }
            case ConstantPoolTag::static_method:
                slot = StaticMethodConstant{};
                if (!valid_method_reference(static_cast<StaticMethodReferenceConstant const*>(constant)->name_and_type_index, nullptr)) {
                    valid = false;
                }
                break;
            case ConstantPoolTag::static_field:
                slot = StaticFieldConstant{};
                require_class_constant(static_cast<StaticFieldReferenceConstant const*>(constant)->class_index);
                break;
            default:
                break;
        }
    }
    if (!valid) {
        std::string message("InternalLinkError: Illegal constant pool: ");
        message.append(name);
        throw_runtime_exception_with_text(nullptr, nullptr, message);
    }
}

void VMClass::layout_instance_references() {
    instance_reference_words.clear();
    for (auto const& field : instance_fields) {
        if (field.is_reference) {
            instance_reference_words.push_back(field.word);
        }
    }
}

void VMClass::layout_static_fields() {
    static_reference_words.clear();
    std::uint64_t total = 0;
    for (auto& field : static_fields) {
        auto const wide = field.type == FieldType::double_value || field.type == FieldType::long_value;
        total += wide ? (total & 1) : 0;
        ASSERT(total <= UINT32_MAX);
        field.word = static_cast<std::uint32_t>(total);
        if (field.is_reference) {
            static_reference_words.push_back(static_cast<std::uint32_t>(total));
        }
        total += wide ? 2 : 1;
    }
    static_words.assign(total, 0);
}

void VMClass::install_methods(VirtualMachine* virtual_machine) {
    for (auto const& [key, method] : methods) {
        method->constant_pool = runtime_constants.data();
        if ((method->flags & native_access_flag) != 0) {
            install_native_method(virtual_machine, method.get());
            continue;
        }
        if (method->code_size() == 0) {
            continue;
        }
        optimize_bytecode_method(virtual_machine, method.get());
    }
}

bool VMClass::link_hierarchy(VirtualMachine* virtual_machine) {
    if (finished_loading) {
        return true;
    }
    link_superclass(virtual_machine);
    link_interfaces(virtual_machine);
    if (!is_interface) {
        build_class_virtual_table();
        build_class_interface_tables();
    } else {
        build_interface_virtual_table();
        build_interface_tables();
    }
    if ((access_flags & abstract_class_flag) == 0 && !is_interface) {
        check_abstract_methods();
    }
    if (constant_pool.entries.size() > ConstantPool::MAX_ENTRIES) {
        Tools::intern_error("too many constant pool items");
    }
    runtime_constants.assign(constant_pool.entries.size(), RuntimeConstant{});
    fill_runtime_constants();
    layout_instance_references();
    layout_static_fields();
    install_methods(virtual_machine);
    virtual_machine->environment->report_unlinked(name);
    finished_loading = true;
    return true;
}

FieldRecord const* VMClass::find_field(VMState* state, FieldReference const* reference, std::int32_t mandatory) const {
    for (auto const& record : instance_fields) {
        if (record.reference.key == reference->key) {
            return &record;
        }
    }
    if (mandatory == 0) {
        return nullptr;
    }
    std::string message("NoSuchFieldError: ");
    message.append(reference->description(name));
    throw_runtime_exception_with_text(state, nullptr, message);
}

FieldRecord const* VMClass::find_static_field(VMState* state, FieldReference const* reference, std::int32_t mandatory) const {
    for (auto const& record : static_fields) {
        if (record.reference.key == reference->key) {
            return &record;
        }
    }
    if (mandatory == 0) {
        return nullptr;
    }
    std::string message("NoSuchFieldError: ");
    message.append(reference->description(name));
    throw_runtime_exception_with_text(state, nullptr, message);
}

bool VMClass::assignable(VMClass const* target) const {
    auto const* source = this;
    for (;;) {
        if (target->is_interface) {
            return source->implements(target);
        }
        auto const* ancestor = source;
        do {
            if (ancestor == target) {
                return true;
            }
            ancestor = ancestor->superclass;
        } while (ancestor != nullptr);
        if (source == nullptr) {
            return false;
        }
        auto const* source_array = dynamic_cast<VMReferenceTypeArrayClass const*>(source);
        if (target == nullptr || source_array == nullptr) {
            return false;
        }
        auto const* target_array = dynamic_cast<VMReferenceTypeArrayClass const*>(target);
        if (target_array == nullptr) {
            return false;
        }
        source = source_array->component_class;
        target = target_array->component_class;
    }
}
}
