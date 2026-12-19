#pragma once

#include "engine/benaphore.hpp"
#include "engine/nlvm/method_extras.hpp"

#include <cstdint>
#include <map>
#include <string>

namespace engine::nlvm {
struct FieldInfo {
    std::string name;
    std::string descriptor;
    std::int32_t offset;
    std::int32_t modifiers;
    bool is_reference = false;
    bool is_wide = false;
    MethodExtras extras;

    FieldInfo(std::string const& field_name, std::string const& field_descriptor, std::int32_t field_modifiers,
              MethodExtras const* field_extras);
};
}
