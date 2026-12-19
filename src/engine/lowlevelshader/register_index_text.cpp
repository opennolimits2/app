#include "engine/lowlevelshader/register_index_text.hpp"

#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

namespace engine::lowlevelshader {
RegisterIndexText* RegisterIndexText::assign(parser::RegisterIndex const& index) {
    offset = index.offset;
    component.assign(index.component);
    identifier.assign(index.identifier);
    return this;
}
}
