#pragma once

#include "engine/flags.hpp"
#include "engine/platform_main.hpp"
#include "engine/spin_lock.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::sdl {
enum class ModifierMask : std::uint64_t {
    caps_lock = 0x10000,
    shift = 0x20000,
    control = 0x40000,
    option = 0x80000,
    command = 0x100000,
};
}

template <>
inline constexpr bool is_flag_enum<engine::sdl::ModifierMask> = true;

namespace engine::sdl {
struct ApplicationState {
    ApplicationMain* application = nullptr;
    void* autorelease_pool = nullptr;
    void* delegate = nullptr;
    std::vector<std::string> arguments;

    static ApplicationState& instance();
};

SpinLock& locale_lock();
SpinLock& local_time_lock();

void update_modifier_keys(ModifierMask modifier_flags);
}
