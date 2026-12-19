#pragma once

#include <cstdint>
#include <vector>

namespace engine {

struct GameObject;

struct VisibleObject {
    GameObject const* object = nullptr;
    std::int32_t level_of_detail = 0;
};

using VisibleObjectList = std::vector<VisibleObject>;

}
