#include "engine/openal_capabilities.hpp"

namespace engine {
OpenAlCapabilities& OpenAlCapabilities::instance() {
    static OpenAlCapabilities capabilities;
    return capabilities;
}
}
