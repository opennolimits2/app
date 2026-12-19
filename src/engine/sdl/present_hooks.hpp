#pragma once

#include <vector>

namespace engine::sdl {

using PresentHook = void (*)();

struct PresentHooks {
    std::vector<PresentHook> before;
    std::vector<PresentHook> after;

    static PresentHooks& instance();
    void add(PresentHook before_hook, PresentHook after_hook);
};

}
