#pragma once

#include "engine/flags.hpp"

namespace engine {
enum class SoundLoadOption {
    in_memory = 1u << 0,
    mono_to_stereo = 1u << 1,
    stereo_to_mono = 1u << 2,
    debug = 1u << 3,
};
}

template <>
inline constexpr bool is_flag_enum<engine::SoundLoadOption> = true;
