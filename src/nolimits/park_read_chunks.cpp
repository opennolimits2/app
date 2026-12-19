#include "nolimits/park_read_chunks.hpp"

#include "engine/file_path.hpp"

#include <string>

namespace nolimits {

bool script_parameter_values_differ(ScriptParameterValue const* first, ScriptParameterValue const* second) {
    if (first->path_value.text != second->path_value.text) {
        return true;
    }
    if (first->string_value != second->string_value) {
        return true;
    }
    if (first->double_value != second->double_value) {
        return true;
    }
    if (first->integer_value != second->integer_value) {
        return true;
    }
    return first->bool_value != second->bool_value;
}
}
