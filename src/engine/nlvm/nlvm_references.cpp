#include "engine/nlvm/nlvm_references.hpp"

#include "engine/nlvm/field_reference.hpp"
#include "engine/nlvm/method_reference.hpp"
#include "engine/nlvm/vm_exception.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace engine::nlvm {
namespace {
std::size_t hash_key(std::string const& key) {
    return std::hash<std::string_view>{}(std::string_view(key.data(), key.size()));
}

constexpr std::int32_t MALFORMED_SIGNATURE = -1;

bool primitive_array_element(char element) {
    switch (element) {
    case 'B':
    case 'C':
    case 'D':
    case 'F':
    case 'I':
    case 'J':
    case 'S':
    case 'Z':
        return true;
    default:
        return false;
    }
}

bool append_until_semicolon(std::string& descriptor, char const*& cursor) {
    char element = 0;
    do {
        element = *cursor++;
        if (element == 0) {
            return false;
        }
        descriptor.push_back(element);
    } while (element != ';');
    return true;
}

bool append_array_element(std::string& descriptor, char const*& cursor) {
    char element = 0;
    do {
        element = *cursor++;
        if (element == 0) {
            return false;
        }
        descriptor.push_back(element);
    } while (element == '[');
    if (element == 'L') {
        return append_until_semicolon(descriptor, cursor);
    }
    return primitive_array_element(element);
}

void collect_descriptor(std::string const& descriptor, std::vector<std::string>* class_names, std::vector<std::string>* descriptors) {
    if (class_names != nullptr) {
        class_names->push_back(readable_type_name(descriptor.c_str()));
    }
    if (descriptors != nullptr) {
        descriptors->push_back(descriptor);
    }
}
}

std::int32_t parse_method_signature(std::int32_t has_this, char const* signature, std::vector<char>* types, std::vector<std::string>* class_names,
                                    std::vector<std::string>* descriptors) {
    std::string descriptor;
    if (types != nullptr) {
        types->clear();
    }
    if (class_names != nullptr) {
        class_names->clear();
    }
    if (descriptors != nullptr) {
        descriptors->clear();
    }
    std::int32_t words = 0;
    if (has_this != 0) {
        if (types != nullptr) {
            types->push_back('L');
        }
        if (class_names != nullptr) {
            class_names->emplace_back("");
        }
        if (descriptors != nullptr) {
            descriptors->emplace_back("");
        }
        words = 1;
    }
    if (signature[0] != '(') {
        return MALFORMED_SIGNATURE;
    }
    auto const collects = class_names != nullptr || descriptors != nullptr;
    auto const* cursor = signature + 1;
    for (auto character = *cursor++; character != 0; character = *cursor++) {
        switch (character) {
        case ')':
            return words;
        case 'B':
        case 'C':
        case 'F':
        case 'I':
        case 'S':
        case 'Z':
        case 'D':
        case 'J':
            if (types != nullptr) {
                types->push_back(character);
            }
            if (collects) {
                descriptor.clear();
                descriptor.push_back(character);
                collect_descriptor(descriptor, class_names, descriptors);
            }
            words += character == 'D' || character == 'J' ? 2 : 1;
            break;
        case '[':
            if (types != nullptr) {
                types->push_back(character);
            }
            descriptor.clear();
            descriptor.push_back(character);
            words += 1;
            if (!append_array_element(descriptor, cursor)) {
                return MALFORMED_SIGNATURE;
            }
            collect_descriptor(descriptor, class_names, descriptors);
            break;
        case 'L':
            if (types != nullptr) {
                types->push_back(character);
            }
            descriptor.clear();
            descriptor.push_back(character);
            words += 1;
            if (!append_until_semicolon(descriptor, cursor)) {
                return MALFORMED_SIGNATURE;
            }
            collect_descriptor(descriptor, class_names, descriptors);
            break;
        default:
            return MALFORMED_SIGNATURE;
        }
    }
    return MALFORMED_SIGNATURE;
}

std::string readable_type_name(char const* descriptor) {
    std::string name;
    auto const length = std::strlen(descriptor);
    std::size_t dimensions = 0;
    while (dimensions < length && descriptor[dimensions] == '[') {
        ++dimensions;
    }
    if (dimensions == length) {
        name.assign("???");
        return name;
    }
    switch (descriptor[dimensions]) {
    case 'B':
        name.assign("byte");
        break;
    case 'C':
        name.assign("char");
        break;
    case 'D':
        name.assign("double");
        break;
    case 'F':
        name.assign("float");
        break;
    case 'I':
        name.assign("int");
        break;
    case 'J':
        name.assign("long");
        break;
    case 'S':
        name.assign("short");
        break;
    case 'V':
        name.assign("void");
        break;
    case 'Z':
        name.assign("bool");
        break;
    case 'L': {
        std::string class_descriptor(descriptor + dimensions);
        auto const size = class_descriptor.size();
        if (size == 2 && class_descriptor[1] == ';') {
            name.assign("null");
            break;
        }
        if (size <= 2 || class_descriptor[size - 1] != ';') {
            name.assign("???");
            return name;
        }
        class_descriptor.erase(size - 1, 1);
        class_descriptor.erase(0, 1);
        name = class_descriptor;
        break;
    }
    default:
        break;
    }
    for (std::size_t dimension = 0; dimension < dimensions; ++dimension) {
        name.append("[]");
    }
    std::ranges::replace(name, '/', '.');
    return name;
}

void FieldReference::set(char const* field_name, char const* field_signature) {
    name.assign(field_name);
    signature.assign(field_signature);
    key.reserve(name.size() + 1 + signature.size());
    key = name;
    key.push_back(' ');
    key.append(signature.data(), signature.size());
    key_hash = hash_key(key);
}

MethodReference::MethodReference(std::string const& method_name, std::string const& method_signature) {
    key.reserve(method_name.size() + method_signature.size() + 1);
    key.assign(method_name);
    key.push_back(' ');
    key.append(method_signature.data(), method_signature.size());
    key_hash = hash_key(key);
    auto const words = parse_method_signature(0, method_signature.c_str(), nullptr, nullptr, nullptr);
    argument_words = static_cast<std::int16_t>(words);
    frame_words = static_cast<std::int16_t>(words + 1);
}

MethodReference::MethodReference(char const* method_name, char const* method_signature) {
    auto const name_length = std::strlen(method_name);
    auto const signature_length = std::strlen(method_signature);
    key.reserve(name_length + signature_length + 1);
    key.assign(method_name);
    key.push_back(' ');
    key.append(method_signature);
    key_hash = hash_key(key);
    auto const words = parse_method_signature(0, method_signature, nullptr, nullptr, nullptr);
    argument_words = static_cast<std::int16_t>(words);
    frame_words = static_cast<std::int16_t>(words + 1);
}

std::int32_t parse_method_return_type(char const* signature, char* type, std::string* class_name, std::string* descriptor) {
    *type = 0;
    if (class_name != nullptr) {
        class_name->clear();
    }
    if (descriptor != nullptr) {
        descriptor->clear();
    }
    if (signature[0] != '(') {
        return MALFORMED_SIGNATURE;
    }
    auto const* cursor = signature + 1;
    for (;;) {
        auto const character = *cursor++;
        if (character == 0) {
            return MALFORMED_SIGNATURE;
        }
        if (character == ')') {
            break;
        }
    }
    if (class_name != nullptr) {
        *class_name = readable_type_name(cursor);
    }
    if (descriptor != nullptr) {
        descriptor->assign(cursor);
    }
    switch (*cursor) {
    case 'B':
    case 'C':
    case 'F':
    case 'I':
    case 'L':
    case 'S':
    case 'Z':
    case '[':
        *type = *cursor;
        return 1;
    case 'D':
    case 'J':
        *type = *cursor;
        return 2;
    case 'V':
        *type = *cursor;
        return 0;
    default:
        return MALFORMED_SIGNATURE;
    }
}
}
