#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::nlvm {
struct MethodReference {
    std::int16_t argument_words = 0;
    std::int16_t frame_words = 0;
    std::size_t key_hash = 0;
    std::string key;

    MethodReference() = default;
    MethodReference(char const* method_name, char const* method_signature);
    MethodReference(std::string const& method_name, std::string const& method_signature);
    std::string description(std::string const& owner_name, std::uint32_t access_flags) const;
    std::string name() const;
    std::string signature() const;
};
}
