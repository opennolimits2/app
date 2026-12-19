#pragma once

#include "nolimits/park_read_chunks.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/script_parameter_value.hpp"

namespace nolimits {

struct ScriptValueStorage {
    ScriptParameterValue value;

    ScriptValueStorage() = default;

    explicit ScriptValueStorage(ScriptParameter const* source) : value(source) {}

    ScriptValueStorage(ScriptValueStorage const&) = delete;
    ScriptValueStorage& operator=(ScriptValueStorage const&) = delete;

    ScriptParameterValue* get() {
        return &value;
    }
};

}
