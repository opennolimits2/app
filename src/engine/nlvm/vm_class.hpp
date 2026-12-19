#pragma once

#include "engine/nlvm/class_name.hpp"
#include "engine/nlvm/constant_pool.hpp"
#include "engine/nlvm/field_reference.hpp"
#include "engine/nlvm/instance_field_reference_constant.hpp"
#include "engine/nlvm/interface_method_reference_constant.hpp"
#include "engine/nlvm/method_reference.hpp"
#include "engine/nlvm/method_reference_constant.hpp"
#include "engine/nlvm/method_reference_equal.hpp"
#include "engine/nlvm/method_reference_hash.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/static_field_reference_constant.hpp"
#include "engine/nlvm/static_method_reference_constant.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace engine::nlvm {
struct RuntimeMethod;

struct VMClass;

struct InterfaceMethodTable {
    VMClass const* interface = nullptr;
    std::vector<RuntimeMethod const*> methods;
};

struct ClassName;

enum class FieldType {
    unresolved,
    integer,
    float_value,
    reference,
    double_value,
    long_value,
};

struct FieldRecord {
    std::uint32_t word = 0;
    FieldReference reference;
    std::uint32_t access_flags = 0;
    FieldType type = FieldType::unresolved;
    bool is_reference = false;

    FieldRecord(std::string const& field_name, std::string const& descriptor, std::uint32_t flags);
};

using MethodTable = std::unordered_map<MethodReference, std::unique_ptr<RuntimeMethod>, MethodReferenceHash, MethodReferenceEqual>;

struct VMState;
struct VirtualMachine;
struct VMArrayClass;
struct VMBuiltInTypeArrayClass;
struct VMReferenceTypeArrayClass;
struct RuntimeConstant;

using ConstantHandler = std::uint32_t* (*)(VMState* state, RuntimeConstant const* constant, std::uint32_t* top);

struct ValueConstant {
    ConstantHandler handler = nullptr;
    std::array<std::uint32_t, 2> value = {};
};

struct ClassConstant {
    VMClass* target = nullptr;
    std::int32_t dimensions = 0;
};

struct InstanceFieldConstant {
    std::uint32_t word = 0;
    FieldType type = FieldType::unresolved;
};

struct VirtualMethodConstant {
    RuntimeMethod const* method = nullptr;
    std::uint32_t virtual_index = 0;
    std::uint16_t argument_words = 0;
};

struct InterfaceMethodConstant {
    VMClass const* interface = nullptr;
    std::uint32_t method_index = 0;
    std::uint16_t argument_words = 0;
};

struct StaticMethodConstant {
    RuntimeMethod const* method = nullptr;
    VMClass* owner = nullptr;
};

struct StaticFieldConstant {
    VMClass* owner = nullptr;
    std::uint32_t* storage = nullptr;
    FieldType type = FieldType::unresolved;
};

struct RuntimeConstant : std::variant<std::monostate, ValueConstant, ClassConstant, InstanceFieldConstant, VirtualMethodConstant,
                                      InterfaceMethodConstant, StaticMethodConstant, StaticFieldConstant> {
    using variant::variant;
};

struct VMClass {
    VMClass(bool interface_flag, std::uint32_t flags, bool system_class_flag, std::string const& source_file_path);
    VMClass(VMClass const&) = delete;
    VMClass& operator=(VMClass const&) = delete;
    virtual ~VMClass();
    virtual VMArrayClass* as_array_class();
    virtual VMBuiltInTypeArrayClass* as_built_in_type_array_class();
    virtual VMReferenceTypeArrayClass* as_reference_type_array_class();
    virtual std::uint32_t object_words(void const* object) const;
    virtual std::uint64_t reference_count(std::uint32_t const* object) const;
    virtual std::uint32_t reference_at(std::uint32_t const* object, std::uint64_t index) const;

    VMClass const* superclass = nullptr;
    std::vector<VMClass const*> interfaces;
    std::vector<RuntimeMethod const*> virtual_methods;
    ConstantPool constant_pool;
    std::string name;
    std::string superclass_name;
    std::vector<std::string> interface_names;
    std::vector<std::uint16_t> string_indices;
    std::vector<RuntimeConstant> runtime_constants;
    std::vector<std::uint32_t> static_words;
    bool static_initialized = false;
    std::vector<FieldRecord> static_fields;
    std::vector<FieldRecord> instance_fields;
    MethodTable methods;
    std::vector<std::uint32_t> static_reference_words;
    std::vector<std::uint32_t> instance_reference_words;
    std::uint32_t instance_word_count = 0;
    std::uint32_t access_flags = 0;
    bool finished_loading = false;
    bool system_class = false;
    bool is_interface = false;
    bool trailing_flag = false;
    std::vector<InterfaceMethodTable> interface_method_tables;
    std::string source_file;

    void set_name(std::string const& fully_qualified_name);
    void set_superclass_name(std::string const& value);
    void set_fields(std::vector<FieldRecord> const& statics, std::vector<FieldRecord> const& instances);
    bool implements(VMClass const* interface) const;
    bool derives_from(VMClass const* other) const;
    bool link_hierarchy(VirtualMachine* virtual_machine);
    bool derives_from_name(ClassName const& class_name) const;
    void add_method(std::unique_ptr<RuntimeMethod> method);
    void link(VMState* state);
    FieldRecord const* find_field(VMState* state, FieldReference const* reference, std::int32_t mandatory) const;
    FieldRecord const* find_static_field(VMState* state, FieldReference const* reference, std::int32_t mandatory) const;
    void link_static_field(VMState* state, StaticFieldReferenceConstant const* constant, std::uint16_t index);
    void link_static_method(VMState* state, StaticMethodReferenceConstant const* constant, std::uint16_t index);
    void link_method(VMState* state, MethodReferenceConstant const* constant, std::uint16_t index);
    void link_interface_method(VMState* state, InterfaceMethodReferenceConstant const* constant, std::uint16_t index);
    void resolve_class_constants(VMState* state);
    void link_instance_field(VMState* state, InstanceFieldReferenceConstant const* constant, std::uint16_t index);
    void link_superclass(VirtualMachine* virtual_machine);
    void link_interfaces(VirtualMachine* virtual_machine);
    void build_class_virtual_table();
    void build_interface_virtual_table();
    void build_interface_tables();
    void build_class_interface_tables();
    void check_abstract_methods() const;
    void fill_runtime_constants();
    void layout_instance_references();
    void layout_static_fields();
    void install_methods(VirtualMachine* virtual_machine);
    RuntimeMethod const* pending_static_initializer(VMState* state) const;
    RuntimeMethod const* find_method(MethodReference const* reference) const;
    RuntimeMethod const* find_declared_method(MethodReference const* reference) const;
    bool assignable(VMClass const* target) const;
    template <typename Constant>
    Constant const* constant_with_tag(std::uint16_t index, ConstantPoolTag tag) const;

private:
    template <typename Constant>
    Constant& runtime_constant_at(std::uint16_t index);
    VMClass* referenced_class(std::uint16_t class_index);
    template <typename Constant>
    Constant const* constant_at(std::uint16_t index) const;
    void mark_trivial_object_constructor();
    bool calls_trivial_super_constructor(RuntimeMethod const& method) const;
    void mark_trivial_derived_constructor();
    bool within_pool(std::uint16_t index) const;
    void require_class_constant(std::uint16_t index) const;
    bool valid_method_reference(std::uint16_t name_and_type_index, MethodReference* reference) const;
    void install_native_method(VirtualMachine* virtual_machine, RuntimeMethod* method);
    void install_field_getter(VirtualMachine* virtual_machine, RuntimeMethod* method, void (*handler)(VMState*, RuntimeMethod const*));
    void optimize_bytecode_method(VirtualMachine* virtual_machine, RuntimeMethod* method);
};

enum class PrimitiveArrayElementType : std::uint8_t {
    boolean_value = 4,
    character = 5,
    float_value = 6,
    double_value = 7,
    byte_value = 8,
    short_value = 9,
    integer = 10,
    long_value = 11,
};

template <typename Constant>
Constant const* VMClass::constant_with_tag(std::uint16_t index, ConstantPoolTag tag) const {
    auto const& entries = constant_pool.entries;
    if (index >= entries.size()) {
        return nullptr;
    }
    auto const* const constant = entries[index].get();
    if (constant == nullptr) {
        return nullptr;
    }
    return constant->tag == tag ? static_cast<Constant const*>(constant) : nullptr;
}
}
