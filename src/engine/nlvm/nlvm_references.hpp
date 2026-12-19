#pragma once

#include "engine/nlvm/field_reference.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::nlvm {

struct ClassNameText {
    char const* text = nullptr;
    std::size_t length = 0;
};

template <typename Value>
struct TypedFieldReference : FieldReference {
    using FieldReference::FieldReference;
};

using IntegerFieldReference = TypedFieldReference<std::int32_t>;
using ObjectFieldReference = TypedFieldReference<void*>;
using DoubleFieldReference = TypedFieldReference<double>;
using FloatFieldReference = TypedFieldReference<float>;
using BooleanFieldReference = TypedFieldReference<bool>;

std::int32_t parse_method_signature(std::int32_t has_this, char const* signature, std::vector<char>* types, std::vector<std::string>* class_names,
                                    std::vector<std::string>* descriptors);
std::int32_t parse_method_return_type(char const* signature, char* type, std::string* class_name, std::string* descriptor);
std::string readable_type_name(char const* descriptor);

constexpr std::size_t java_name_hash(char const* text, std::size_t length) {
    std::size_t name_hash = 0;
    std::size_t multiplier = 1;
    for (auto index = length; index > 0; --index) {
        name_hash += multiplier * static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<signed char>(text[index - 1])));
        multiplier = multiplier * 31;
    }
    return name_hash;
}

}
