#include "engine/lowlevelshader/parameter_binding.hpp"

#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::lowlevelshader::parser {
ParameterBinding::ParameterBinding() {
    parts.fill(empty_identifier());
}

BindingIndexShape ParameterBinding::range_mask() const {
    std::int32_t mask = 0;
    if (ranges[0].indexed) {
        mask = ranges[0].ranged ? 0x10 : 1;
    }
    for (std::size_t index = 1; index < ranges.size(); ++index) {
        if (!ranges[index].indexed) {
            continue;
        }
        auto const single = 1 << index;
        mask = !ranges[index].ranged ? mask | single : mask | (single << 4);
    }
    return static_cast<BindingIndexShape>(mask);
}
}
