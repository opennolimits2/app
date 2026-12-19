#pragma once

#include "engine/file_path.hpp"
#include "engine/internal_openal_implementation.hpp"
#include "engine/sound_mixer.hpp"

#include <cstdint>
#include <memory>

namespace engine {
struct InternalOpenAlDevice {
    std::unique_ptr<InternalOpenAlImplementation> implementation;
    bool opened = false;

    InternalOpenAlImplementation* open(bool loopback);
};
}
