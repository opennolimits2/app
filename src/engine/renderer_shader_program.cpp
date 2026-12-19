#include "engine/csv_helper.hpp"
#include "engine/material_shader.hpp"

#include <string>

namespace engine {

void append_shader_program_binding(std::string& text, char const* prefix, char const* vertex_program, char const* fragment_program) {
    if (prefix != nullptr) {
        text.append(prefix);
    }
    text.append("bindNLVertexProgram(\"");
    text.append(vertex_program);
    text.append("\");\n");
    if (prefix != nullptr) {
        text.append(prefix);
    }
    text.append("bindNLFragmentProgram(\"");
    text.append(fragment_program);
    text.append("\");\n");
}

}
