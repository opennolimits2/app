#pragma once

#include "engine/file_path.hpp"
#include "engine/render_program_expression.hpp"
#include "engine/universal_render_program.hpp"

#include <string>
#include <vector>

namespace engine::renderprogramparser {
struct ParamList : InternObject {
    std::vector<double> values;

    explicit ParamList(double value) : values{value} {
    }
};
}
