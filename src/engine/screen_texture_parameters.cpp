#include "engine/program_environment.hpp"

#include "engine/renderer.hpp"

namespace engine {
ScreenTextureParameters& ScreenTextureParameters::instance() {
    static ScreenTextureParameters parameters = {};
    return parameters;
}
}
