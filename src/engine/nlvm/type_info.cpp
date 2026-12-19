#include "engine/nlvm/nlvm_syntax.hpp"

#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_references.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/scalar_math.hpp"
#include "engine/nlvm/class_name.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>

namespace engine::nlvm {
bool TypeInfo::is_numeric_type() const {
    if (type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& descriptor = this->descriptor->name;
    if (descriptor.size() != 1) {
        return false;
    }
    switch (descriptor[0]) {
    case 'B':
    case 'C':
    case 'D':
    case 'F':
    case 'I':
    case 'S':
    case 'J':
        return true;
    default:
        return false;
    }
}

bool TypeInfo::is_arithmetic_type() const {
    return has_descriptor_character('B') || has_descriptor_character('C') || has_descriptor_character('D') || has_descriptor_character('F') ||
           has_descriptor_character('I') || has_descriptor_character('S') || has_descriptor_character('J');
}

bool TypeInfo::is_integral_type() const {
    if (type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& descriptor = this->descriptor->name;
    if (descriptor.size() != 1) {
        return false;
    }
    auto const character = descriptor[0];
    return character == 'B' || character == 'C' || character == 'I' || character == 'S';
}

char TypeInfo::computational_type() const {
    if (type != TypeInfoType::descriptor) {
        return 0;
    }
    auto const& descriptor = this->descriptor->name;
    if (descriptor.size() > 1) {
        return descriptor[0] == 'L' || descriptor[0] == '[' ? 'L' : 0;
    }
    if (descriptor.empty()) {
        return 0;
    }
    switch (descriptor[0]) {
    case 'B':
    case 'C':
    case 'I':
    case 'S':
    case 'Z':
        return 'I';
    case 'F':
        return 'F';
    case 'L':
        return 'L';
    case 'D':
        return 'D';
    case 'J':
        return 'J';
    default:
        return 0;
    }
}

bool TypeInfo::is_boolean_type() const {
    if (type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& descriptor = this->descriptor->name;
    return descriptor.size() == 1 && descriptor[0] == 'Z';
}

bool TypeInfo::is_string_type(Compiler const* compiler) const {
    if (type != TypeInfoType::descriptor) {
        return false;
    }
    return same_name(descriptor.get(), compiler->string_class_name);
}

bool TypeInfo::has_descriptor_character(char character) const {
    if (type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& descriptor = this->descriptor->name;
    return descriptor.size() == 1 && descriptor[0] == character;
}

bool TypeInfo::is_integral_or_long_type() const {
    return is_integral_type() || has_descriptor_character('J');
}

namespace {
constexpr std::size_t ARRAY_DESCRIPTOR_MINIMUM_SIZE = 2;
}

bool TypeInfo::is_null_type() const {
    if (type != TypeInfoType::descriptor) {
        return false;
    }
    return descriptor->name == "L;";
}

bool TypeInfo::is_reference_type() const {
    if (type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& name = descriptor->name;
    if (name.size() >= ARRAY_DESCRIPTOR_MINIMUM_SIZE && name[0] == '[') {
        return true;
    }
    if (name.empty()) {
        return false;
    }
    return name[0] == 'L';
}

bool TypeInfo::is_array_type() const {
    if (type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& name = descriptor->name;
    return name.size() >= ARRAY_DESCRIPTOR_MINIMUM_SIZE && name[0] == '[';
}

std::string TypeInfo::to_string(bool verbose) const {
    std::string result;
    switch (type) {
    case TypeInfoType::class_name: {
        if (verbose) {
            result.assign("class ");
        }
        auto const& name = descriptor->name;
        if (name.size() > 1 && name[0] == '[') {
            result.append(readable_type_name(name.c_str()));
            break;
        }
        std::string dotted(name);
        slashes_to_dots(dotted);
        result.append(dotted);
        break;
    }
    case TypeInfoType::package_name: {
        if (verbose) {
            result.assign("package ");
        }
        std::string dotted(descriptor->name);
        slashes_to_dots(dotted);
        result.append(dotted);
        break;
    }
    case TypeInfoType::descriptor:
        result = readable_type_name(descriptor->name.c_str());
        break;
    case TypeInfoType::method_descriptor:
        result.assign("method");
        break;
    default:
        break;
    }
    if (result.empty()) {
        log_notice("Unknown type in convertToPrintableString: '%s'\n", descriptor->name.c_str());
        result.assign("???");
    }
    return result;
}

void TypeInfo::assign_type_symbol(Symbol* symbol, TypeInfoType type, char const* null_message, char const* empty_message) {
    if (symbol == nullptr) {
        Tools::intern_error(null_message);
    }
    if (descriptor.get() != symbol) {
        descriptor = IntrusivePointer<Symbol>::retained(symbol);
    }
    this->type = type;
    if (symbol->name.empty()) {
        Tools::intern_error(empty_message);
    }
}

TypeInfo* TypeInfo::assign(TypeInfo const& other) {
    type = other.type;
    descriptor = other.descriptor;
    return this;
}

void TypeInfo::set_class_name(Symbol* symbol) {
    assign_type_symbol(symbol, TypeInfoType::class_name, "class type name is nullptr", "zero length class name");
}

void TypeInfo::set_package_name(Symbol* symbol) {
    assign_type_symbol(symbol, TypeInfoType::package_name, "package type name is nullptr", "zero length package name");
}

void TypeInfo::set_descriptor(Symbol* symbol) {
    assign_type_symbol(symbol, TypeInfoType::descriptor, "value type descriptor is nullptr", "zero length value descriptor");
}

void TypeInfo::set_method_descriptor(Symbol* symbol) {
    assign_type_symbol(symbol, TypeInfoType::method_descriptor, "method type descriptor is nullptr", "zero length method descriptor");
}

bool TypeInfo::equals(TypeInfo const& other) const {
    if (type != other.type) {
        return false;
    }
    if (descriptor == other.descriptor) {
        return true;
    }
    if (descriptor == nullptr || other.descriptor == nullptr) {
        return false;
    }
    return same_name(descriptor.get(), other.descriptor.get());
}

std::size_t TypeInfo::array_dimensions() const {
    if (descriptor == nullptr) {
        return 0;
    }
    auto const* text = descriptor->name.c_str();
    if (text[0] != '[') {
        return 0;
    }
    std::size_t count = 0;
    do {
        ++count;
    } while (text[count] == '[');
    return count;
}
}
