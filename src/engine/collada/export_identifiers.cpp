#include "engine/collada/export_identifiers.hpp"

#include "engine/allege.hpp"
#include "engine/collada/model_conversion.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <string>
#include <utility>

namespace engine::collada {
namespace {
constexpr std::size_t NUMBER_BUFFER_SIZE = 0x100;
}

std::size_t ExportIdentifiers::new_key() {
    auto const key = keys.size() + 1;
    ASSERT(key != 0);
    keys.try_emplace(std::pair<std::size_t, void const*>{key, nullptr}, key);
    return key;
}

std::string ExportIdentifiers::identifier(void const* object, char const* prefix) {
    std::string result(prefix == nullptr ? "" : prefix);
    std::size_t number = 0;
    if (object == nullptr) {
        number = new_key();
    } else {
        std::pair<std::size_t, void const*> const key{0, object};
        auto const position = keys.find(key);
        if (position != keys.end()) {
            number = position->second;
        } else {
            number = keys.size() + 1;
            keys.emplace(key, number);
        }
    }
    std::array<char, NUMBER_BUFFER_SIZE> buffer;
    std::snprintf(buffer.data(), buffer.size(), "%zu", number);
    result.append(buffer.data());
    return result;
}
}
