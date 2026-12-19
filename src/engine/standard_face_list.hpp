#pragma once

#include "engine/face_list.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/standard_face.hpp"

#include <cstdint>
#include <functional>
#include <vector>

namespace engine {
struct StandardFaceList : FaceList {
    ~StandardFaceList() override;
    std::int32_t face_count() const override;
    StandardFace* face(std::int32_t index) const override;

    std::vector<StandardFace> faces;

    void add(StandardFace const& face);
    void reserve(std::int32_t count);
    void resize_faces(std::int32_t count, bool keep_existing);
    void remove_face(std::int32_t index, bool swap_with_last);
};
}
