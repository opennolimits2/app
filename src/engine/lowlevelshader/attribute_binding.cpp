#include "engine/lowlevelshader/attribute_binding.hpp"

#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

namespace engine::lowlevelshader::parser {
AttributeBinding::AttributeBinding() {
    parts.fill(empty_identifier());
}
}
