#include "engine/engine_option.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/renderer.hpp"
#include "engine/shadow_reset.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace engine {
std::int32_t EntityWithStateBit::register_render_state_switch() {
    auto& registry = render_state_switch_registry();
    auto const count = registry.size();
    for (std::uint64_t slot = 0; slot != INT32_MAX; ++slot) {
        if (slot == count) {
            registry.push_back(this);
            return static_cast<std::int32_t>(count);
        }
        if (registry[slot] != nullptr) {
            continue;
        }
        ASSERT(count >= slot);
        registry[slot] = this;
        return static_cast<std::int32_t>(slot);
    }
    return -1;
}

EntityWithStateBit::EntityWithStateBit(RenderStateSwitchFlag initial_state_flags) : state_flags(initial_state_flags) {
}

EntityWithStateBit::~EntityWithStateBit() {
    if (index != 0xffffffff) {
        unregister_render_state_switch(static_cast<std::int32_t>(index));
        index = 0xffffffff;
    }
}
}
