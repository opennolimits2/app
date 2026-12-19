#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/standard_face.hpp"
#include "engine/strip_face.hpp"
#include "engine/strip_node.hpp"
#include "engine/triangle_strip.hpp"
#include "engine/triangle_strip_search.hpp"

#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace engine {

namespace {

constexpr std::size_t MAXIMUM_TREE_STEPS_FOR_EARLY_CHOICE = 9;

}

TriangleStripListPointer build_triangle_strips(std::vector<StandardFace>* triangles) {
    TriangleStripListPointer result{new TriangleStripList{}};
    StripNode::SearchScratch scratch;
    auto const count = triangles->size();
    std::unique_ptr<StripFace[]> faces{new StripFace[count]};
    for (std::size_t index = 0; index != count; ++index) {
        auto& face = faces[index];
        auto const& triangle = (*triangles)[index];
        face.vertices = triangle.vertices;
        face.material = triangle.material;
        face.visited = false;
        face.consumed = false;
        face.neighbors.clear();
    }
    StripFace::link_neighbors(faces.get(), faces.get() + count);
    auto remaining = count;
    while (remaining != 0) {
        StripNodePointer best_tree;
        std::size_t best_steps = 0;
        std::size_t selected_steps = 0;
        auto chosen = false;
        for (std::size_t index = 0; index != count; ++index) {
            auto* const face = &faces[index];
            if (face->consumed) {
                continue;
            }
            StripNodePointer root{new StripNode(face, -1, -1, -1, true)};
            root->expand_root(scratch);
            auto const steps = root->select_path(scratch);
            if (steps <= best_steps) {
                continue;
            }
            best_tree = std::move(root);
            if (steps == remaining || steps > MAXIMUM_TREE_STEPS_FOR_EARLY_CHOICE) {
                selected_steps = steps;
                chosen = true;
                break;
            }
            best_steps = steps;
        }
        if (!chosen) {
            ASSERT(best_tree != nullptr);
            selected_steps = best_steps;
            ASSERT(selected_steps != 0);
        }
        auto strip = best_tree->build_strip(selected_steps);
        ASSERT(remaining >= selected_steps);
        remaining -= selected_steps;
        best_tree.reset();
        ASSERT(strip != nullptr);
        result->strips.push_back(std::move(strip));
    }
    faces.reset();
    result->merge_strips();
    return result;
}

}
