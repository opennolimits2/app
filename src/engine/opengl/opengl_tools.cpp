#include "engine/opengl/opengl_tools.hpp"

#include "engine/log_function.hpp"
#include "engine/opengl/opengl.hpp"

#include <array>
#include <cstddef>
#include <cstdio>

namespace engine::opengl {
namespace {
constexpr std::size_t ERROR_TEXT_CAPACITY = 0x100;
}

bool check_gl_error(char const* context) {
    auto const error = glGetError();
    if (error == 0) {
        return false;
    }
    std::array<char, ERROR_TEXT_CAPACITY> unknown;
    char const* text = nullptr;
    switch (error) {
    case GL_INVALID_ENUM:
        text = "invalid enum";
        break;
    case GL_INVALID_VALUE:
        text = "invalid value";
        break;
    case GL_INVALID_OPERATION:
        text = "invalid operation";
        break;
    case GL_OUT_OF_MEMORY:
        text = "out of memory";
        break;
    default:
        std::snprintf(unknown.data(), unknown.size(), "unknown error code 0x%X", error);
        text = unknown.data();
    }
    log_at_level(LogLevel::warning)("glGetError returned: %s\n", text);
    if (context != nullptr) {
        log_at_level(LogLevel::warning)("%s\n", context);
    }
    return true;
}
}
