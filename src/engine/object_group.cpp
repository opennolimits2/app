#include "engine/object_group.hpp"

#include "engine/object_face.hpp"
#include "engine/scene_model_loading.hpp"

#include <algorithm>
#include <vector>

namespace engine {
namespace {
struct ObjectFaceMaterialLess {
    bool operator()(ObjectFace const& first, ObjectFace const& second) const {
        return first.material_index < second.material_index;
    }
};
}

void ObjectGroup::sort_faces_by_material() {
    std::sort(faces.begin(), faces.end(), ObjectFaceMaterialLess{});
}
}
