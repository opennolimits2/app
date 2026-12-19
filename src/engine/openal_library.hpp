#pragma once

#include "engine/file_path.hpp"
#include "engine/internal_openal_device.hpp"
#include "engine/sound_mixer.hpp"
#include "engine/sound_mixer_buffer.hpp"
#include "engine/sound_mixer_source.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

inline std::unique_ptr<InternalOpenAlDevice> internal_openal_device;
FilePath& openal_library_path();

void release_openal_library();
bool openal_library_loaded();
bool load_openal_library(FilePath const& library, std::uint64_t unused, std::uint32_t use_internal);

}
