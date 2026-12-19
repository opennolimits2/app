#pragma once

#include "engine/object_face.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct ObjectGroup {
    std::string name;
    std::vector<ObjectFace> faces;
    bool is_object;

    void sort_faces_by_material();
};
}
