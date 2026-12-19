#include "engine/strip_node.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/strip_face.hpp"
#include "engine/triangle_strip.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace engine {
namespace {
using Corners = StripNode::Corners;

using SearchScratch = StripNode::SearchScratch;

std::uint64_t strip_depth(StripNode* node, SearchScratch& scratch) {
    auto& current = scratch.current;
    auto& next = scratch.next;
    current.clear();
    current.push_back(node);
    if (current.empty()) {
        return 0;
    }
    std::uint64_t levels = 0;
    for (;;) {
        next.clear();
        for (auto* entry : current) {
            for (auto const& child : entry->children) {
                next.push_back(child.get());
            }
        }
        ++levels;
        std::swap(current, next);
        if (current.empty()) {
            return levels;
        }
    }
}

void clear_visited(StripNode* node, SearchScratch& scratch) {
    auto& stack = scratch.current;
    stack.clear();
    stack.push_back(node);
    while (!stack.empty()) {
        auto* const top = stack.back();
        top->face->visited = false;
        stack.pop_back();
        for (auto const& child : top->children) {
            stack.push_back(child.get());
        }
    }
}
}

std::optional<Corners> StripNode::expansion_corners(StripFace const& face, StripFace const& candidate) {
    auto const first = face.vertices[0];
    auto const second = face.vertices[1];
    auto const third = face.vertices[2];
    auto const candidate_first = candidate.vertices[0];
    auto const candidate_second = candidate.vertices[1];
    auto const candidate_third = candidate.vertices[2];
    if (first == candidate_first) {
        if (second == candidate_third) {
            return Corners{second, first, candidate_second};
        }
        if (third == candidate_second) {
            return Corners{first, third, candidate_third};
        }
    }
    if (second == candidate_second) {
        if (first == candidate_third) {
            return Corners{second, first, candidate_first};
        }
        if (third == candidate_first) {
            return Corners{candidate_first, second, candidate_third};
        }
    }
    if (third == candidate_third) {
        if (second == candidate_first) {
            return Corners{candidate_third, candidate_first, candidate_second};
        }
        if (first == candidate_second) {
            return Corners{first, candidate_third, candidate_first};
        }
    }
    if (first == candidate_second && second == candidate_first) {
        return Corners{candidate_first, first, candidate_third};
    }
    if (second == candidate_third && third == candidate_second) {
        return Corners{candidate_second, second, candidate_first};
    }
    if (third == candidate_first && first == candidate_third) {
        return Corners{first, candidate_first, candidate_second};
    }
    return std::nullopt;
}

StripNode::StripNode(StripFace* face, std::int32_t first, std::int32_t second, std::int32_t third, bool continues_from_second)
    : face(face), first(first), second(second), third(third), continues_from_second(continues_from_second), best_child(nullptr) {}

std::optional<StripNode::Corners> StripNode::continuation_corners(StripFace const& candidate) const {
    auto const& vertices = candidate.vertices;
    if (continues_from_second) {
        if (vertices[0] == second && vertices[2] == third) {
            return Corners{third, second, vertices[1]};
        }
        if (vertices[1] == second && vertices[0] == third) {
            return Corners{third, second, vertices[2]};
        }
        if (vertices[2] == second && vertices[1] == third) {
            return Corners{third, second, vertices[0]};
        }
        return std::nullopt;
    }
    if (vertices[0] == first && vertices[1] == third) {
        return Corners{first, third, vertices[2]};
    }
    if (vertices[2] == first && vertices[0] == third) {
        return Corners{first, third, vertices[1]};
    }
    if (vertices[1] == first && vertices[2] == third) {
        return Corners{first, third, vertices[0]};
    }
    return std::nullopt;
}

void StripNode::extend_chain() {
    auto* node = this;
    auto* current_face = node->face;
    current_face->visited = true;
    while (!current_face->neighbors.empty()) {
        StripNode* created = nullptr;
        for (auto* const candidate : current_face->neighbors) {
            if (candidate->consumed) {
                continue;
            }
            if (candidate->visited) {
                continue;
            }
            if (candidate->material.get() != current_face->material.get()) {
                continue;
            }
            auto const corners = node->continuation_corners(*candidate);
            if (!corners) {
                continue;
            }
            created = node->children
                          .emplace_back(std::make_unique<StripNode>(candidate, corners->first, corners->second, corners->third,
                                                                    !node->continues_from_second))
                          .get();
            break;
        }
        if (created == nullptr) {
            return;
        }
        node = created;
        current_face = node->face;
        current_face->visited = true;
    }
}

void StripNode::expand_root(SearchScratch& scratch) {
    face->visited = true;
    for (auto* const candidate : face->neighbors) {
        if (candidate->consumed) {
            continue;
        }
        if (candidate->visited) {
            continue;
        }
        if (face->material.get() != candidate->material.get()) {
            continue;
        }
        auto const corners = StripNode::expansion_corners(*face, *candidate);
        if (!corners) {
            continue;
        }
        auto* const child = children
                                .emplace_back(std::make_unique<StripNode>(candidate, corners->first, corners->second, corners->third,
                                                                          !continues_from_second))
                                .get();
        child->extend_chain();
        clear_visited(child, scratch);
    }
    face->visited = false;
}

std::size_t StripNode::select_path(SearchScratch& scratch) {
    std::size_t steps = 0;
    auto* cursor = this;
    for (;;) {
        ++steps;
        auto const child_count = static_cast<std::int32_t>(cursor->children.size());
        if (child_count == 0) {
            cursor->best_child = nullptr;
            return steps;
        }
        std::int32_t selected = 0;
        if (child_count >= 2) {
            std::uint64_t best_depth = 0;
            for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(child_count); ++index) {
                auto const depth = strip_depth(cursor->children[index].get(), scratch);
                if (depth > best_depth) {
                    best_depth = depth;
                    selected = static_cast<std::int32_t>(index);
                }
            }
        }
        auto* const next = cursor->children[selected].get();
        cursor->best_child = next;
        cursor = next;
        if (next == nullptr) {
            return steps;
        }
    }
}

std::array<std::int32_t, 3> StripNode::ordered_first_triangle(std::array<std::int32_t, 3> const& vertices, std::int32_t edge_first,
                                                              std::int32_t edge_second) {
    auto const first_vertex = vertices[0];
    auto const second_vertex = vertices[1];
    auto const third_vertex = vertices[2];
    auto first_matches_edge_second = false;
    auto second_matches_edge_first = false;
    auto direct = false;
    auto resolved = false;
    std::int32_t alternate = 0;
    std::int32_t candidate = 0;
    if (first_vertex == edge_first) {
        if (second_vertex == edge_second) {
            direct = true;
        } else {
            first_matches_edge_second = first_vertex == edge_second;
            second_matches_edge_first = second_vertex == edge_first;
            if (second_matches_edge_first && first_matches_edge_second) {
                direct = true;
            } else if (third_vertex == edge_second) {
                alternate = edge_second;
                candidate = second_vertex;
                resolved = true;
            }
        }
    } else {
        first_matches_edge_second = first_vertex == edge_second;
        second_matches_edge_first = second_vertex == edge_first;
        direct = second_matches_edge_first && first_matches_edge_second;
    }
    if (!direct && !resolved) {
        if (third_vertex == edge_first) {
            alternate = edge_first;
            candidate = second_vertex;
            if (first_matches_edge_second) {
                resolved = true;
            }
        }
        if (!resolved) {
            auto const third_matches_edge_second = third_vertex == edge_second;
            auto const matches =
                (second_matches_edge_first && third_matches_edge_second) || (third_vertex == edge_first && second_vertex == edge_second);
            candidate = matches ? first_vertex : -1;
            alternate = third_vertex;
        }
    }
    if (direct) {
        alternate = third_vertex;
        candidate = third_vertex;
    }
    std::int32_t second = 0;
    if (first_vertex == candidate) {
        second = second_vertex;
    } else if (second_vertex == candidate) {
        second = alternate;
    } else if (alternate == candidate) {
        return {candidate, first_vertex, second_vertex};
    } else {
        second = -1;
    }
    auto third = alternate == second ? first_vertex : -1;
    if (second_vertex == second) {
        third = alternate;
    }
    return {candidate, second, first_vertex == second ? second_vertex : third};
}

std::unique_ptr<TriangleStrip> StripNode::build_strip(std::size_t steps) {
    auto strip = std::make_unique<TriangleStrip>();
    strip->material = face->material;
    face->consumed = true;
    auto* next = best_child;
    if (next == nullptr) {
        strip->indices.reserve(3);
        strip->indices.insert(strip->indices.end(), face->vertices.begin(), face->vertices.end());
        return strip;
    }
    strip->indices.reserve(steps + 2);
    auto const ordered = ordered_first_triangle(face->vertices, next->first, next->second);
    strip->indices.insert(strip->indices.end(), ordered.begin(), ordered.end());
    do {
        strip->indices.push_back(next->third);
        next->face->consumed = true;
        next = next->best_child;
    } while (next != nullptr);
    return strip;
}

StripNode::~StripNode() {
    while (!children.empty()) {
        auto const child = std::move(children.back());
        children.pop_back();
        std::move(child->children.begin(), child->children.end(), std::back_inserter(children));
        child->children.clear();
    }
}
}
