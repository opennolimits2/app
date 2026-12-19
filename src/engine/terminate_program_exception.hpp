#pragma once

#include "engine/runtime_exception.hpp"

#include <string>

namespace engine {
struct TerminateProgramException : RuntimeException {
    explicit TerminateProgramException(std::string const& message);
};
}
