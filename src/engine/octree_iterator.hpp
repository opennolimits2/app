#pragma once

#include "engine/game_object.hpp"

namespace engine {
struct GameObject;

struct OctreeIterator {
    virtual ~OctreeIterator() = default;

    virtual bool accepts(GameObject* object) = 0;
    virtual void apply(GameObject* object) = 0;
};
}
