#include "engine/chromatic_aberration.hpp"

namespace engine {
ChromaticAberration& ChromaticAberration::instance() {
    static ChromaticAberration parameters;
    return parameters;
}
}
