#include "engine/shadow_manager.hpp"

#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/octree.hpp"
#include "engine/renderer.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

float& clipped_view_distance() {
    return EngineInitParameters::instance().clipped_view_distance;
}

std::unique_ptr<Octree>& scene_octree() {
    static std::unique_ptr<Octree> octree;
    return octree;
}

std::unique_ptr<Octree>& secondary_octree() {
    static std::unique_ptr<Octree> octree;
    return octree;
}

bool Octree::has_objects() const {
    if (root == nullptr) {
        return false;
    }
    return root->has_objects();
}

namespace {
constexpr std::uint8_t registered_octree_flag = 0x8;
}

void Octree::register_in_engine() {
    auto& registered = octrees();
    if (std::find(registered.begin(), registered.end(), this) != registered.end()) {
        return;
    }
    flags |= registered_octree_flag;
    registered.push_back(this);
}

void Octree::unregister_from_engine() {
    if ((flags & registered_octree_flag) == 0) {
        return;
    }
    auto& registered = octrees();
    auto const found = std::find(registered.begin(), registered.end(), this);
    if (found == registered.end()) {
        return;
    }
    flags = static_cast<decltype(flags)>(flags & ~registered_octree_flag);
    registered.erase(found);
}
}
