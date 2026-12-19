#pragma once

#include "engine/file_path.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>

namespace nolimits {
struct ScriptParameter;
struct ScriptParameterValue {
    double double_value = 0.0;
    engine::FilePath path_value;
    std::string string_value;
    std::int32_t integer_value = 0;
    bool bool_value = false;
    std::array<std::int32_t, 3> identifiers = {0, 0, -1};

    ScriptParameterValue() = default;
    explicit ScriptParameterValue(ScriptParameter const* source);
};

using ScriptParameterMap = std::map<std::string, ScriptParameterValue>;
}
