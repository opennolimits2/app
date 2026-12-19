#pragma once

#include "engine/runtime_exception.hpp"

namespace engine {
struct QuitProgramWhileDeviceLostException : RuntimeException {
    QuitProgramWhileDeviceLostException();
};
}
