#include "engine/spot_shadow_requests.hpp"

#include "engine/perspective_shadow_map_manager.hpp"

#include <cstdint>

namespace engine {

namespace {

std::int32_t spot_shadow_request_count = 0;

}

void acquire_spot_shadow_request() {
    auto& count = spot_shadow_request_count;
    count = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) + 1u);
}

void release_spot_shadow_request() {
    auto& count = spot_shadow_request_count;
    auto const previous = count;
    auto const remaining = static_cast<std::int32_t>(static_cast<std::uint32_t>(previous) - 1u);
    if (previous < 1) {
        return;
    }
    count = remaining;
    auto* manager = PerspectiveShadowMapManager::instance();
    if (manager == nullptr) {
        return;
    }
    if (manager->spot_shadow_count < previous) {
        return;
    }
    do {
        manager->remove_last_spot_shadow_map();
        manager = PerspectiveShadowMapManager::instance();
    } while (manager->spot_shadow_count > spot_shadow_request_count);
}

}
