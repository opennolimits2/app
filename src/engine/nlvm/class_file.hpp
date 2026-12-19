#pragma once

#include "engine/benaphore.hpp"
#include "engine/file_path.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/constant_pool.hpp"
#include "engine/nlvm/field_info.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/method_info.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine::nlvm {
struct VMClass;

struct ClassFile : RefObject {
    ClassFile(bool is_interface_flag, std::uint32_t class_modifiers, ClassSourcePath const* first_source_path,
              MethodExtras const* class_extras, FilePath const* second_source_path);
    ~ClassFile() override;

    std::uint32_t modifiers = 0;
    std::int32_t instance_words = 0;
    bool is_interface = false;
    bool documented = true;
    std::string first_path;
    bool first_path_is_class_root = false;
    std::string second_path;
    std::string name;
    std::string super_class_name;
    std::vector<std::string> interface_names;
    std::vector<FieldInfo> fields;
    std::vector<std::unique_ptr<MethodInfo>> methods;
    ConstantPool constant_pool;
    std::vector<std::uint16_t> string_constant_uses;
    std::vector<std::string> referenced_class_names;
    MethodExtras extras;

    void add_interface(std::string const& interface_name);
    void add_method(std::unique_ptr<MethodInfo> method);
    void set_name(std::string const& fully_qualified_name);
    void set_super_class_name(std::string const& value);
    void add_string_constant_use(std::uint16_t constant_pool_index);
    void shrink_to_fit();
    std::unique_ptr<VMClass> create_vm_class() const;
    Opcode translated_constant_opcode(Opcode opcode, std::uint32_t index) const;
};
}
