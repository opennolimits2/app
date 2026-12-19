#include "engine/nlvm/class_file.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/constant_pool.hpp"
#include "engine/nlvm/field_info.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/method_info.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/nlvm_method_info.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_opcode.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::nlvm {
ClassFile::ClassFile(bool is_interface_flag, std::uint32_t class_modifiers, ClassSourcePath const* first_source_path,
                     MethodExtras const* class_extras, FilePath const* second_source_path)
    : modifiers(class_modifiers),
      is_interface(is_interface_flag),
      first_path(first_source_path->path.text),
      first_path_is_class_root(first_source_path->is_class_root),
      second_path(second_source_path->text),
      extras(*class_extras) {
    constant_pool.entries.push_back(std::shared_ptr<ConstantInfo>());
    first_path.shrink_to_fit();
    second_path.shrink_to_fit();
}

ClassFile::~ClassFile() = default;

void ClassFile::add_string_constant_use(std::uint16_t constant_pool_index) {
    ASSERT(constant_pool_index != 0 && constant_pool.entries.size() > constant_pool_index);
    string_constant_uses.push_back(constant_pool_index);
}

Opcode ClassFile::translated_constant_opcode(Opcode opcode, std::uint32_t index) const {
    auto const* const constant = constant_pool.entries.data()[index].get();
    if (constant == nullptr) {
        return opcode;
    }
    auto const tag = constant->tag;
    if (opcode == Opcode::ldc2_w) {
        return tag == ConstantPoolTag::double_64 ? Opcode::ldc2_w_double : opcode;
    }
    if (opcode == Opcode::ldc_w) {
        if (tag == ConstantPoolTag::integer) {
            return Opcode::ldc_w_int;
        }
        return tag == ConstantPoolTag::float_32 ? Opcode::ldc_w_float : opcode;
    }
    if (tag == ConstantPoolTag::integer) {
        return Opcode::ldc_int;
    }
    return tag == ConstantPoolTag::float_32 ? Opcode::ldc_float : opcode;
}

void ClassFile::set_name(std::string const& fully_qualified_name) {
    ASSERT(!fully_qualified_name.empty());
    name = fully_qualified_name;
}

void ClassFile::set_super_class_name(std::string const& value) {
    super_class_name = value;
}

void ClassFile::add_interface(std::string const& interface_name) {
    interface_names.push_back(interface_name);
}

void ClassFile::add_method(std::unique_ptr<MethodInfo> method) {
    methods.push_back(std::move(method));
}

void ClassFile::shrink_to_fit() {
    constant_pool.entries.shrink_to_fit();
    interface_names.shrink_to_fit();
    fields.shrink_to_fit();
    methods.shrink_to_fit();
    string_constant_uses.shrink_to_fit();
    referenced_class_names.shrink_to_fit();
}

namespace {
constexpr std::uint32_t static_flag = 8;
}

std::unique_ptr<VMClass> ClassFile::create_vm_class() const {
    auto vm_class = std::make_unique<VMClass>(is_interface, modifiers, first_path_is_class_root, second_path);
    vm_class->set_superclass_name(super_class_name);
    vm_class->set_name(name);
    vm_class->constant_pool.entries.assign(constant_pool.entries.begin(), constant_pool.entries.end());
    vm_class->interface_names = interface_names;
    vm_class->string_indices = string_constant_uses;
    vm_class->instance_word_count = static_cast<std::uint32_t>(instance_words);
    std::vector<FieldRecord> instances;
    std::vector<FieldRecord> statics;
    instances.reserve(fields.size());
    statics.reserve(fields.size());
    for (auto const& field : fields) {
        FieldRecord record(field.name, field.descriptor, static_cast<std::uint32_t>(field.modifiers));
        record.word = static_cast<std::uint32_t>(field.offset);
        ((record.access_flags & static_flag) != 0 ? statics : instances).push_back(record);
    }
    vm_class->set_fields(statics, instances);
    for (auto const& method_info : methods) {
        auto method = std::make_unique<RuntimeMethod>(vm_class.get(), method_info->name.c_str(), method_info->descriptor.c_str(),
                                                      method_info->modifiers, &method_info->line_numbers);
        method->maximum_stack_words = static_cast<std::uint32_t>(method_info->max_stack_words);
        method->set_maximum_local_words(static_cast<std::uint32_t>(method_info->max_local_words));
        auto const code_size = static_cast<std::uint32_t>(method_info->code_end - method_info->code_begin);
        if (code_size != 0) {
            auto* const code = method->allocate_code(code_size);
            std::memcpy(code, method_info->code_begin, code_size);
        }
        vm_class->add_method(std::move(method));
    }
    return vm_class;
}
}
