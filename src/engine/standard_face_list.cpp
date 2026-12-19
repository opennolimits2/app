#include "engine/standard_face_list.hpp"

#include "engine/allege.hpp"
#include "engine/foot_step_sound_setup.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_mesh.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace engine {
void StandardFaceList::remove_face(std::int32_t index, bool swap_with_last) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const count = faces.size();
    ASSERT_VECTOR_INDEX(position, count);
    if (swap_with_last) {
        auto const next_position = static_cast<std::int64_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(index) + 1));
        if (static_cast<std::uint64_t>(next_position) < count) {
            faces[position] = faces[count - 1];
        }
        faces.pop_back();
        return;
    }
    faces.erase(faces.begin() + static_cast<std::ptrdiff_t>(position));
}

StandardFaceList::~StandardFaceList() = default;

void StandardFaceList::resize_faces(std::int32_t count, bool keep_existing) {
    ASSERT(count >= 0);
    auto const wanted = static_cast<std::size_t>(static_cast<std::uint32_t>(count));
    if (faces.size() == wanted) {
        return;
    }
    if (!keep_existing && faces.capacity() < wanted) {
        faces = std::vector<StandardFace>(wanted);
        return;
    }
    faces.resize(wanted);
}

void StandardFaceList::add(StandardFace const& face) {
    faces.push_back(face);
}

std::int32_t StandardFaceList::face_count() const {
    return static_cast<std::int32_t>(faces.size());
}

StandardFace* StandardFaceList::face(std::int32_t index) const {
    return const_cast<StandardFace*>(faces.data()) + index;
}

void StandardFaceList::reserve(std::int32_t count) {
    if (count < 0) {
        return;
    }
    faces.reserve(static_cast<std::uint32_t>(count));
}
}
