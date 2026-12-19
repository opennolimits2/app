#include "engine/nlvm/field_info.hpp"

#include "engine/nlvm/method_extras.hpp"

#include <cstdint>
#include <string>

namespace engine::nlvm {
FieldInfo::FieldInfo(std::string const& field_name, std::string const& field_descriptor, std::int32_t field_modifiers,
                     MethodExtras const* field_extras)
    : name(field_name), descriptor(field_descriptor), offset(-1), modifiers(field_modifiers), extras(*field_extras) {
    auto const first = descriptor.empty() ? 0 : descriptor.front();
    is_reference = first == 'L' || first == '[';
    is_wide = first == 'J' || first == 'D';
}
}
