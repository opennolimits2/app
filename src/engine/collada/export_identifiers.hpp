#pragma once

#include "engine/collada/collada_export.hpp"

#include <cstddef>
#include <map>
#include <string>
#include <utility>

namespace engine::collada {
struct ExportIdentifiers {
    std::map<std::pair<std::size_t, void const*>, std::size_t> keys;

    std::size_t new_key();
    std::string identifier(void const* object, char const* prefix);
};
}
