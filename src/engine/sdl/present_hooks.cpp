#include "engine/sdl/present_hooks.hpp"

#include <vector>

namespace engine::sdl {

PresentHooks& PresentHooks::instance() {
    static PresentHooks hooks;
    return hooks;
}

void PresentHooks::add(PresentHook before_hook, PresentHook after_hook) {
    if (before_hook != nullptr) {
        before.push_back(before_hook);
    }
    if (after_hook != nullptr) {
        after.push_back(after_hook);
    }
}

}
