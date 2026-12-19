#include "engine/nlvm/vm_exception.hpp"

#include "engine/nlvm/method_reference.hpp"
#include "engine/nlvm/nlvm_references.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/nlvm/class_name.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace engine::nlvm {
namespace {
std::string slashes_replaced(char const* text) {
    std::string converted = text;
    slashes_to_dots(converted);
    return converted;
}
}

VMRuntimeException::VMRuntimeException(std::int32_t code) : exit_code(code), is_exit(true) {}

VMRuntimeException::~VMRuntimeException() = default;

char const* VMRuntimeException::what() const noexcept {
    return message.c_str();
}

VMRuntimeException::VMRuntimeException(char const* name, VMState const* state, std::uint8_t const* instruction_pointer) : message(name) {
    if (state == nullptr) {
        return;
    }
    state->collect_stack_trace(&stack_trace, instruction_pointer);
}

std::string MethodReference::description(std::string const& class_name, std::uint32_t access_flags) const {
    auto const method_name = name();
    auto const method_signature = signature();
    return method_description(class_name.c_str(), method_name.c_str(), method_signature.c_str(), access_flags);
}

std::string method_description(char const* class_name, char const* method_name, char const* descriptor, std::uint32_t access_flags) {
    auto const flags = static_cast<AccessFlag>(access_flags);
    std::string description;
    if (has_flag(flags, AccessFlag::public_access)) {
        description.append("public ");
    }
    if (has_flag(flags, AccessFlag::private_access)) {
        description.append("private ");
    }
    if (has_flag(flags, AccessFlag::protected_access)) {
        description.append("protected ");
    }
    if (has_flag(flags, AccessFlag::static_access)) {
        description.append("static ");
    }
    if (has_flag(flags, AccessFlag::final_access)) {
        description.append("final ");
    }
    if (has_flag(flags, AccessFlag::synchronized_access)) {
        description.append("synchronized ");
    }
    if (has_flag(flags, AccessFlag::volatile_access)) {
        description.append("volatile ");
    }
    if (has_flag(flags, AccessFlag::transient_access)) {
        description.append("transient ");
    }
    if (has_flag(flags, AccessFlag::native_access)) {
        description.append("native ");
    }
    if (has_flag(flags, AccessFlag::abstract_access)) {
        description.append("abstract ");
    }
    if (has_flag(flags, AccessFlag::strict_access)) {
        description.append("strict ");
    }
    std::string return_type;
    if (descriptor[0] == '(') {
        for (auto const* position = descriptor + 1; *position != '\0';) {
            if (*position++ == ')') {
                return_type = readable_type_name(position);
                break;
            }
        }
    }
    auto const is_void_constructor = std::strcmp(method_name, "<init>") == 0 && return_type == "void";
    if (is_void_constructor && class_name != nullptr) {
        description.append(slashes_replaced(class_name));
    } else {
        description.append(return_type);
        description.push_back(' ');
        if (class_name != nullptr) {
            description.append(slashes_replaced(class_name));
            description.push_back('.');
        }
        description.append(method_name);
    }
    description.push_back('(');
    std::vector<std::string> class_names;
    parse_method_signature(!has_flag(flags, AccessFlag::static_access), descriptor, nullptr, &class_names, nullptr);
    auto written = false;
    for (auto const& name : class_names) {
        if (name.empty()) {
            continue;
        }
        if (written) {
            description.push_back(',');
        }
        description.append(name);
        written = true;
    }
    description.push_back(')');
    return description;
}
}
