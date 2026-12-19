#pragma once

#include "engine/renderer_backend.hpp"

#include <string>

namespace engine {

struct RendererProbe {
    RendererBackend backend = RendererBackend::automatic;
    bool usable = false;
    bool software = false;
    std::string device_name;
    std::string reason;
};

}
