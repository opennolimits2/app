#pragma once

#include "engine/v_string_w.hpp"
#include "engine/wide_string.hpp"

namespace engine {

struct ScopedTempString {
    TempStringTemplate<256> storage;

    VStringW& string() {
        return storage;
    }
};

}
