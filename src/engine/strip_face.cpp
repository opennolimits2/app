#include "engine/strip_face.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace engine {
void StripFace::link_neighbors(StripFace* first, StripFace* last) {
    std::map<std::int32_t, std::vector<StripFace*>> faces_by_vertex;
    for (auto* face = first; face != last; ++face) {
        for (std::size_t corner = 0; corner != 3; ++corner) {
            faces_by_vertex[face->vertices[corner]].push_back(face);
        }
    }
    for (auto* face = first; face != last; ++face) {
        for (std::size_t corner = 0; corner != 3; ++corner) {
            for (auto* other : faces_by_vertex.find(face->vertices[corner])->second) {
                if (other == face) {
                    continue;
                }
                if (other->material.get() != face->material.get()) {
                    continue;
                }
                if (std::ranges::find(face->neighbors, other) != face->neighbors.end()) {
                    continue;
                }
                face->neighbors.push_back(other);
            }
        }
    }
}
}
