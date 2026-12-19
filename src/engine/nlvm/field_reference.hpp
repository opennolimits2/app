#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace engine::nlvm {
struct FieldReference {
    std::string key;
    std::string name;
    std::string signature;
    std::size_t key_hash = 0;

    FieldReference() = default;
    FieldReference(char const* field_name, char const* field_signature);
    FieldReference(std::string const& field_name, std::string const& field_signature);
    void set(char const* field_name, char const* field_signature);
    std::string description(std::string const& owner_name) const;
};
}
