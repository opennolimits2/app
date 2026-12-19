#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/strip_face.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace engine {
struct TriangleStrip;

struct StripNode {
    struct Corners {
        std::int32_t first;
        std::int32_t second;
        std::int32_t third;
    };

    struct SearchScratch {
        std::vector<StripNode*> current;
        std::vector<StripNode*> next;
    };

    StripFace* face;
    std::int32_t first;
    std::int32_t second;
    std::int32_t third;
    bool continues_from_second;
    StripNode* best_child;
    std::vector<std::unique_ptr<StripNode>> children;

    StripNode(StripFace* face, std::int32_t first, std::int32_t second, std::int32_t third, bool continues_from_second);
    StripNode(StripNode const&) = delete;
    StripNode& operator=(StripNode const&) = delete;
    ~StripNode();

    void expand_root(SearchScratch& scratch);
    std::size_t select_path(SearchScratch& scratch);
    std::unique_ptr<TriangleStrip> build_strip(std::size_t steps);

private:
    std::optional<Corners> continuation_corners(StripFace const& candidate) const;
    static std::optional<Corners> expansion_corners(StripFace const& face, StripFace const& candidate);
    void extend_chain();
    static std::array<std::int32_t, 3> ordered_first_triangle(std::array<std::int32_t, 3> const& vertices, std::int32_t edge_first,
                                                              std::int32_t edge_second);
};
}
