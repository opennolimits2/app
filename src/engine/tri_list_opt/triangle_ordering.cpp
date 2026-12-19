#include "engine/tri_list_opt/triangle_ordering.hpp"

#include "engine/tri_list_opt/tri_list_adapter.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <list>
#include <stdexcept>
#include <vector>

namespace engine::tri_list_opt {
namespace {
constexpr std::size_t LAST_TRIANGLE_CACHE_POSITIONS = 3;
constexpr std::size_t INDEX_LIMIT_SHIFT = 31;
constexpr std::size_t INDEX_LIMIT_FACTOR = 3;

struct VertexData {
    std::int32_t cache_position = -1;
    float score = 0;
    std::int32_t added_triangles = 0;
    std::int32_t remaining_triangles = 0;
    std::vector<std::int32_t> triangles;

    float computed_score(float cache_scale) const {
        if (remaining_triangles == 0) {
            return -1.0f;
        }
        auto base = 0.0f;
        auto const position = cache_position;
        if (position >= 0) {
            base = 0.75f;
            if (static_cast<std::uint32_t>(position) >= LAST_TRIANGLE_CACHE_POSITIONS) {
                auto const decay = static_cast<float>(position - static_cast<std::int32_t>(LAST_TRIANGLE_CACHE_POSITIONS));
                base = std::pow(1.0f - decay * cache_scale, 1.5f);
            }
        }
        auto const valence = static_cast<float>(static_cast<std::uint32_t>(remaining_triangles));
        return std::pow(valence, -0.5f) * 2.0f + base;
    }
};

struct TriangleData {
    float score = 0;
    std::array<std::int32_t, 3> vertices = {};
    bool added = false;
};

struct CacheNode {
    std::int32_t vertex = 0;
    VertexData* data = nullptr;
};

struct Candidate {
    std::int32_t best = -1;
    float best_score = -1.0f;
    std::int32_t second = -1;
    float second_score = -1.0f;

    void consider(std::int32_t triangle, float score) {
        if (score > best_score) {
            if (best_score > second_score) {
                second_score = best_score;
                second = best;
            }
            best = triangle;
            best_score = score;
        }
        if (score > second_score) {
            second = triangle;
            second_score = score;
        }
    }
};

float compute_cache_scale(std::size_t cache_size) {
    return 1.0f / static_cast<float>(cache_size - LAST_TRIANGLE_CACHE_POSITIONS);
}

void move_to_front(std::list<CacheNode>& cache, std::int32_t vertex, VertexData* data) {
    auto const found = std::find_if(cache.begin(), cache.end(), [vertex](CacheNode const& node) { return node.vertex == vertex; });
    if (found == cache.end()) {
        cache.push_front({.vertex = vertex, .data = data});
        return;
    }
    cache.splice(cache.begin(), cache, found);
}

void release_nodes(std::list<CacheNode>& cache, std::list<CacheNode>::iterator first) {
    for (auto node = first; node != cache.end(); ++node) {
        node->data->cache_position = -1;
    }
    cache.erase(first, cache.end());
}

void collect_candidates(VertexData const& vertex, std::vector<std::int32_t>& candidates) {
    auto const added = static_cast<std::uint32_t>(vertex.added_triangles);
    for (std::uint32_t index = 0; index < added; ++index) {
        auto const triangle = vertex.triangles[index];
        if (triangle < 0) {
            continue;
        }
        if (std::find(candidates.begin(), candidates.end(), triangle) == candidates.end()) {
            candidates.push_back(triangle);
        }
    }
}

void update_cache(std::list<CacheNode>& cache, std::size_t cache_size, std::vector<std::int32_t>& candidates) {
    candidates.clear();
    if (cache.empty() || cache_size == 0) {
        release_nodes(cache, cache.begin());
        return;
    }
    auto const cache_scale = compute_cache_scale(cache_size);
    std::size_t position = 0;
    auto node = cache.begin();
    while (node != cache.end() && position < cache_size) {
        auto& vertex = *node->data;
        vertex.cache_position = static_cast<std::int32_t>(position);
        collect_candidates(vertex, candidates);
        vertex.score = vertex.computed_score(cache_scale);
        ++position;
        ++node;
    }
    release_nodes(cache, node);
}

void remove_triangle(VertexData& vertex, std::int32_t triangle) {
    auto const added = static_cast<std::uint32_t>(vertex.added_triangles);
    for (std::uint32_t index = 0; index < added; ++index) {
        if (vertex.triangles[index] == triangle) {
            vertex.triangles[index] = -1;
            return;
        }
    }
}
}

void optimize_triangle_ordering(std::size_t cache_size, std::size_t vertex_count, std::size_t index_count, TriListAdapter* source,
                                TriListAdapter* destination) {
    if (cache_size <= LAST_TRIANGLE_CACHE_POSITIONS) {
        throw std::runtime_error("invalid cacheSize");
    }
    if ((index_count >> INDEX_LIMIT_SHIFT) >= INDEX_LIMIT_FACTOR) {
        throw std::runtime_error("too many indices");
    }
    auto const triangle_count = index_count / 3;
    std::vector<VertexData> vertices(vertex_count);
    std::vector<TriangleData> triangles(triangle_count);
    auto const has_triangles = static_cast<std::int32_t>(triangle_count) >= 1;
    auto const loop_triangle_count = static_cast<std::uint32_t>(triangle_count);
    if (has_triangles) {
        for (std::size_t triangle = 0; triangle < loop_triangle_count; ++triangle) {
            for (std::int32_t corner = 0; corner < 3; ++corner) {
                auto const vertex = source->index(triangle, corner);
                triangles[triangle].vertices[static_cast<std::size_t>(corner)] = vertex;
                ++vertices[static_cast<std::uint32_t>(vertex)].remaining_triangles;
            }
        }
    }
    if (vertex_count != 0) {
        auto const cache_scale = compute_cache_scale(cache_size);
        for (auto& vertex : vertices) {
            if (vertex.remaining_triangles == 0) {
                vertex.score = -1.0f;
                continue;
            }
            vertex.triangles.resize(static_cast<std::uint32_t>(vertex.remaining_triangles), -1);
            vertex.score = vertex.computed_score(cache_scale);
        }
    }
    if (!has_triangles) {
        return;
    }
    Candidate selection;
    for (std::size_t triangle = 0; triangle < loop_triangle_count; ++triangle) {
        auto& data = triangles[triangle];
        for (std::int32_t corner = 0; corner < 3; ++corner) {
            auto& vertex = vertices[static_cast<std::uint32_t>(source->index(triangle, corner))];
            vertex.triangles[static_cast<std::uint32_t>(vertex.added_triangles)] = static_cast<std::int32_t>(triangle);
            ++vertex.added_triangles;
            data.score = vertex.score + data.score;
        }
        selection.consider(static_cast<std::int32_t>(triangle), data.score);
    }
    auto next = selection.best;
    auto second = selection.second;
    auto second_score = selection.second_score;
    std::list<CacheNode> cache;
    std::vector<std::int32_t> candidates;
    for (std::size_t output = 0; output != loop_triangle_count; ++output) {
        if (next < 0) {
            Candidate fallback;
            for (std::size_t index = 0; index < loop_triangle_count; ++index) {
                if (triangles[index].added) {
                    continue;
                }
                fallback.consider(static_cast<std::int32_t>(index), triangles[index].score);
            }
            next = fallback.best;
            second = fallback.second;
            second_score = fallback.second_score;
        }
        auto& chosen = triangles[static_cast<std::size_t>(static_cast<std::ptrdiff_t>(next))];
        for (std::int32_t corner = 0; corner < 3; ++corner) {
            auto const vertex_index = chosen.vertices[static_cast<std::size_t>(corner)];
            destination->set_index(output, corner, vertex_index);
            auto& vertex = vertices[static_cast<std::uint32_t>(vertex_index)];
            --vertex.remaining_triangles;
            remove_triangle(vertex, next);
            move_to_front(cache, vertex_index, &vertex);
        }
        chosen.added = true;
        update_cache(cache, cache_size, candidates);
        Candidate scored = {.second = second, .second_score = second_score};
        for (auto const candidate_index : candidates) {
            auto& candidate = triangles[static_cast<std::uint32_t>(candidate_index)];
            if (candidate.added) {
                continue;
            }
            auto score = 0.0f;
            for (auto const vertex_index : candidate.vertices) {
                score = vertices[static_cast<std::uint32_t>(vertex_index)].score + score;
            }
            candidate.score = score;
            scored.consider(candidate_index, score);
        }
        second = scored.second;
        second_score = scored.second_score;
        if (scored.best >= 0) {
            next = scored.best;
            continue;
        }
        next = -1;
        if (second < 0) {
            continue;
        }
        if (!triangles[static_cast<std::uint32_t>(second)].added) {
            next = second;
        }
        second = -1;
        second_score = -1.0f;
    }
}
}
