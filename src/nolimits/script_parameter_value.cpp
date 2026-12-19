#include "nolimits/script_parameter_value.hpp"

#include "engine/file_path.hpp"
#include "nolimits/park_read_chunks.hpp"

#include <string>

namespace nolimits {
ScriptParameterValue::ScriptParameterValue(ScriptParameter const* source)
    : double_value(source->default_double), path_value(source->resource_path), string_value(source->default_text),
      integer_value(source->default_int), bool_value(source->default_bool_value) {}
}
