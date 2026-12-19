#include "engine/intrusive_pointer.hpp"
#include "nolimits/background_models.hpp"

#include "engine/allege.hpp"
#include "engine/face_list.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/scene_model.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vertex.hpp"
#include "nolimits/terrain.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <list>
#include <map>
#include <new>
#include <set>
#include <vector>

namespace nolimits {

namespace {

struct ReducerEdge;
struct ReducerFace;

struct ReducerVertex {
    engine::Vertex vertex;
    std::int32_t reference_count = 0;
    std::int32_t index = -1;
    std::vector<ReducerEdge*> edges;
    std::vector<ReducerFace*> faces;
};

struct ReducerEdge {
    std::array<ReducerVertex*, 2> vtx = {};
    std::int32_t refcnt = 0;
    float cost = -1.0f;
    std::int32_t generation = 0;
    std::uint8_t collapsible = 1;
    std::vector<ReducerFace*> faces;
};

struct ReducerFace {
    engine::IntrusivePointer<engine::RefObject> material;
    std::array<ReducerVertex*, 3> vertices = {};
    std::array<ReducerEdge*, 3> edges = {};
    engine::Vector3<float> normal;
    ReducerFace* previous_active_face = nullptr;
    ReducerFace* next_active_face = nullptr;

    ReducerFace() = default;
    ReducerFace(ReducerFace const&) = delete;
    ReducerFace& operator=(ReducerFace const&) = delete;
};

struct EdgeCostOrder {
    bool operator()(ReducerEdge const* left, ReducerEdge const* right) const {
        return left->cost < right->cost;
    }
};

template <typename Element>
void remove_swapping_last(std::vector<Element*>& elements, Element* value) {
    auto const count = elements.size();
    ASSERT(count != 0);
    auto* const last = elements[count - 1];
    if (last != value) {
        auto position = count - 1;
        while (true) {
            ASSERT(position != 0);
            --position;
            if (elements[position] == value) {
                break;
            }
        }
        elements[position] = last;
    }
    elements.pop_back();
}

struct EdgeQueue {
    std::list<ReducerEdge*> pending;
    std::map<ReducerEdge*, std::list<ReducerEdge*>::iterator> pending_positions;
    std::multiset<ReducerEdge*, EdgeCostOrder> sorted;

    void reset() {
        pending_positions.clear();
        pending.clear();
        sorted.clear();
    }

    void push(ReducerEdge* edge) {
        pending.push_front(edge);
        pending_positions.emplace(edge, pending.begin());
    }

    void erase(ReducerEdge* edge) {
        auto const position = pending_positions.find(edge);
        if (position != pending_positions.end()) {
            pending.erase(position->second);
            pending_positions.erase(position);
            return;
        }
        auto range = sorted.equal_range(edge);
        for (auto candidate = range.first; candidate != range.second; ++candidate) {
            if (*candidate == edge) {
                sorted.erase(candidate);
                return;
            }
        }
    }

    ReducerEdge* pop() {
        if (!sorted.empty()) {
            auto const sorted_first = sorted.begin();
            auto* const sorted_edge = *sorted_first;
            if (!pending.empty()) {
                auto* const pending_edge = pending.back();
                if (pending_edge->cost < sorted_edge->cost) {
                    pending.pop_back();
                    pending_positions.erase(pending_edge);
                    return pending_edge;
                }
            }
            sorted.erase(sorted_first);
            return sorted_edge;
        }
        if (pending.empty()) {
            return nullptr;
        }
        auto* const pending_edge = pending.back();
        pending.pop_back();
        pending_positions.erase(pending_edge);
        return pending_edge;
    }

    void update(ReducerEdge* edge, float cost) {
        auto const position = pending_positions.find(edge);
        if (position != pending_positions.end()) {
            pending.erase(position->second);
            edge->cost = cost;
            sorted.insert(edge);
            pending_positions.erase(position);
            return;
        }
        auto range = sorted.equal_range(edge);
        for (auto candidate = range.first; candidate != range.second; ++candidate) {
            if (*candidate == edge) {
                auto const following = std::next(candidate);
                sorted.erase(candidate);
                edge->cost = cost;
                sorted.emplace_hint(following, edge);
                return;
            }
        }
        edge->cost = cost;
    }
};

bool off_axis(ReducerVertex const* vertex) {
    return vertex->vertex.position.x != 0.0f || vertex->vertex.position.z != 0.0f;
}

struct BackgroundMeshReducer {
    std::vector<ReducerVertex> vertices;
    std::vector<ReducerFace> faces;
    std::vector<ReducerEdge> edges;
    std::vector<ReducerVertex*> vertex_pointers;
    ReducerFace* first_active_face = nullptr;
    std::int32_t active_face_count = 0;
    std::int32_t generation = 0;
    std::vector<ReducerFace*> scratch;
    EdgeQueue queue;

    void reset();
    void remove_unused_vertices();
    void build(engine::StandardMesh* mesh);
    float collapse_cost(ReducerEdge* edge);
    void remove_edge(ReducerEdge* edge);
    void remove_face(ReducerFace* face);
    void collapse(ReducerEdge* edge);
    engine::IntrusivePointer<engine::StandardMesh> build_result();
};

void BackgroundMeshReducer::reset() {
    vertex_pointers.clear();
    vertices.clear();
    first_active_face = nullptr;
    active_face_count = 0;
    faces.clear();
    queue.reset();
    edges.clear();
}

void BackgroundMeshReducer::remove_unused_vertices() {
    for (auto index = vertex_pointers.size(); index != 0; --index) {
        if (vertex_pointers[index - 1]->reference_count != 0) {
            continue;
        }
        if (index < vertex_pointers.size()) {
            vertex_pointers[index - 1] = vertex_pointers.back();
        }
        vertex_pointers.pop_back();
    }
}

void BackgroundMeshReducer::build(engine::StandardMesh* mesh) {
    reset();
    auto const vertex_total = mesh->get_vertex_count();
    vertex_pointers.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(vertex_total)));
    std::vector<ReducerVertex>(static_cast<std::size_t>(static_cast<std::int64_t>(vertex_total))).swap(vertices);
    for (std::int32_t index = 0; index < vertex_total; ++index) {
        auto& record = vertices[static_cast<std::size_t>(index)];
        mesh->get_vertex(static_cast<std::uint32_t>(index), &record.vertex);
        vertex_pointers.push_back(&record);
    }
    auto const triangle_total = static_cast<std::int32_t>(mesh->node_container()->triangle_count());
    std::vector<ReducerFace>(static_cast<std::size_t>(static_cast<std::int64_t>(triangle_total))).swap(faces);
    std::vector<ReducerEdge>(static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(triangle_total * 3)))).swap(edges);
    std::int32_t edge_count = 0;
    for (std::int32_t index = 0; index < triangle_total; ++index) {
        auto& face = faces[static_cast<std::size_t>(index)];
        std::array<std::int32_t, 3> indices;
        mesh->node_container()->triangle(index, indices, &face.material);
        auto attach = [&](std::size_t slot) {
            auto* const vertex = vertex_pointers[static_cast<std::size_t>(static_cast<std::int64_t>(indices[slot]))];
            face.vertices[slot] = vertex;
            vertex->faces.push_back(&face);
            ++vertex->reference_count;
            return vertex;
        };
        auto* const first = attach(0);
        auto interior = off_axis(first);
        auto* const second = attach(1);
        if (!off_axis(second)) {
            interior = false;
        }
        auto* const third = attach(2);
        if (!off_axis(third)) {
            interior = false;
        }
        for (std::size_t corner = 0; corner != 3; ++corner) {
            auto* const origin = vertex_pointers[static_cast<std::size_t>(static_cast<std::int64_t>(indices[corner]))];
            auto* const target = vertex_pointers[static_cast<std::size_t>(static_cast<std::int64_t>(indices[(corner + 1) % 3]))];
            ReducerEdge* edge = nullptr;
            for (auto* const candidate : origin->edges) {
                auto* const candidate_first = candidate->vtx[0];
                ReducerVertex* endpoint;
                if (candidate_first == target) {
                    endpoint = target;
                } else if (candidate->vtx[1] == target) {
                    endpoint = candidate_first;
                } else {
                    continue;
                }
                ASSERT(endpoint == origin || candidate->vtx[1] == origin);
                edge = candidate;
                break;
            }
            if (edge == nullptr) {
                edge = &edges[static_cast<std::size_t>(edge_count)];
                edge->vtx[0] = origin;
                edge->vtx[1] = target;
                origin->edges.push_back(edge);
                ++origin->reference_count;
                target->edges.push_back(edge);
                ++edge_count;
                ++target->reference_count;
            }
            if (!interior) {
                edge->collapsible = 0;
            }
            face.edges[corner] = edge;
            edge->faces.push_back(&face);
            ++edge->refcnt;
        }
        engine::triangle_normal(face.vertices[0]->vertex.position, face.vertices[1]->vertex.position, face.vertices[2]->vertex.position, face.normal);
        ASSERT(face.previous_active_face == nullptr);
        auto* const previous_first = first_active_face;
        if (previous_first != nullptr) {
            previous_first->previous_active_face = &face;
        }
        face.next_active_face = previous_first;
        first_active_face = &face;
        ++active_face_count;
    }
    for (std::int32_t index = 0; index < edge_count; ++index) {
        auto& edge = edges[static_cast<std::size_t>(index)];
        auto const cost = collapse_cost(&edge);
        edge.cost = cost;
        if (cost < FLT_MAX) {
            queue.push(&edge);
        }
    }
    remove_unused_vertices();
    queue.pending.sort([](ReducerEdge const* left, ReducerEdge const* right) { return left->cost > right->cost; });
}

float BackgroundMeshReducer::collapse_cost(ReducerEdge* edge) {
    if (edge->collapsible == 0 || edge->faces.size() == 1) {
        return FLT_MAX;
    }
    scratch.clear();
    auto* const first = edge->vtx[0];
    auto* const second = edge->vtx[1];
    for (auto* const end : {first, second}) {
        for (auto* const incident : end->edges) {
            auto const first_height = incident->vtx[0]->vertex.position.y;
            auto const second_height = incident->vtx[1]->vertex.position.y;
            if (first_height > 0.0f && second_height <= 0.0f) {
                return FLT_MAX;
            }
            if (second_height > 0.0f && first_height <= 0.0f) {
                return FLT_MAX;
            }
            if (incident->faces.size() == 1) {
                return FLT_MAX;
            }
            for (auto* const face : incident->faces) {
                if (std::find(scratch.begin(), scratch.end(), face) == scratch.end()) {
                    scratch.push_back(face);
                }
            }
        }
    }
    auto const& first_position = first->vertex.position;
    auto const& second_position = second->vertex.position;
    auto minimum_dot = 1.0f;
    if (!scratch.empty()) {
        auto const middle_x = (first_position.x + second_position.x) * 0.5f;
        auto const middle_y = (first_position.y + second_position.y) * 0.5f;
        auto const middle_z = (first_position.z + second_position.z) * 0.5f;
        for (auto index = scratch.size(); index-- != 0;) {
            auto const& face = *scratch[index];
            auto const has_first = face.vertices[0] == first || face.vertices[1] == first || face.vertices[2] == first;
            auto const has_second = face.vertices[0] == second || face.vertices[1] == second || face.vertices[2] == second;
            if (has_first && has_second) {
                continue;
            }
            std::array<engine::Vector3<float>, 3> corners;
            for (std::size_t corner = 0; corner != 3; ++corner) {
                auto const* const vertex = face.vertices[corner];
                if (vertex == first || vertex == second) {
                    corners[corner] = {.x = middle_x, .y = middle_y, .z = middle_z};
                } else {
                    corners[corner] = vertex->vertex.position;
                }
            }
            engine::Vector3<float> const second_to_third = {
                .x = corners[1].x - corners[2].x, .y = corners[1].y - corners[2].y, .z = corners[1].z - corners[2].z};
            engine::Vector3<float> const second_to_first = {
                .x = corners[1].x - corners[0].x, .y = corners[1].y - corners[0].y, .z = corners[1].z - corners[0].z};
            engine::Vector3<float> normal;
            engine::cross_dispatched(second_to_third, second_to_first, normal);
            if (normal.y <= 0.0f) {
                return FLT_MAX;
            }
        }
        for (std::size_t index = 0; index + 1 < scratch.size(); ++index) {
            auto const& left = scratch[index]->normal;
            for (auto position = index + 1; position != scratch.size(); ++position) {
                auto const& right = scratch[position]->normal;
                auto const dot = left.x * right.x + left.y * right.y + left.z * right.z;
                minimum_dot = dot < minimum_dot ? dot : minimum_dot;
            }
        }
    }
    auto const delta_x = first_position.x - second_position.x;
    auto const delta_y = first_position.y - second_position.y;
    auto const delta_z = first_position.z - second_position.z;
    auto const length = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
    auto const halved = (1.0 - static_cast<double>(minimum_dot)) * 0.5;
    auto const limited = halved < 1.0 ? halved : 1.0;
    auto const weight = static_cast<float>(halved > 0.0 ? limited : 0.0);
    return length * (weight * 2.0f + 1.0f);
}

void BackgroundMeshReducer::remove_edge(ReducerEdge* edge) {
    remove_swapping_last(edge->vtx[0]->edges, edge);
    --edge->vtx[0]->reference_count;
    remove_swapping_last(edge->vtx[1]->edges, edge);
    --edge->vtx[1]->reference_count;
    queue.erase(edge);
}

void BackgroundMeshReducer::remove_face(ReducerFace* face) {
    ASSERT(active_face_count != 0);
    ASSERT(first_active_face != nullptr);
    for (std::size_t corner = 0; corner != 3; ++corner) {
        auto* const edge = face->edges[corner];
        remove_swapping_last(edge->faces, face);
        if (--edge->refcnt == 0) {
            remove_edge(edge);
        }
        auto* const vertex = face->vertices[corner];
        remove_swapping_last(vertex->faces, face);
        --vertex->reference_count;
    }
    if (face->previous_active_face != nullptr) {
        auto* const next = face->next_active_face;
        face->previous_active_face->next_active_face = next;
        if (next != nullptr) {
            next->previous_active_face = face->previous_active_face;
        }
        --active_face_count;
        return;
    }
    ASSERT(first_active_face == face);
    auto* const next = face->next_active_face;
    first_active_face = next;
    if (next != nullptr) {
        next->previous_active_face = nullptr;
    }
    face->next_active_face = nullptr;
    --active_face_count;
}

void BackgroundMeshReducer::collapse(ReducerEdge* edge) {
    for (auto index = edge->faces.size(); index-- != 0;) {
        remove_face(edge->faces[index]);
    }
    auto* const kept = edge->vtx[0];
    auto* const removed = edge->vtx[1];
    {
        auto& keeper = kept->vertex;
        auto const& other = removed->vertex;
        auto const position_x = (keeper.position.x + other.position.x) * 0.5f;
        auto const position_y = (keeper.position.y + other.position.y) * 0.5f;
        auto const position_z = (keeper.position.z + other.position.z) * 0.5f;
        auto const sum_x = keeper.normal.x + other.normal.x;
        auto const sum_y = keeper.normal.y + other.normal.y;
        auto const sum_z = keeper.normal.z + other.normal.z;
        auto const length = std::sqrt(sum_x * sum_x + sum_y * sum_y + sum_z * sum_z);
        engine::Vector3<float> normal;
        if (!(length < 0x1p-22f)) {
            auto const inverse = 1.0f / length;
            normal = {.x = sum_x * inverse, .y = sum_y * inverse, .z = sum_z * inverse};
        }
        auto const coordinate_x = (keeper.texture_coordinates[0].x + other.texture_coordinates[0].x) * 0.5f;
        auto const coordinate_y = (keeper.texture_coordinates[0].y + other.texture_coordinates[0].y) * 0.5f;
        keeper.position = {.x = position_x, .y = position_y, .z = position_z};
        keeper.normal = normal;
        keeper.texture_coordinates[0] = {.x = coordinate_x, .y = coordinate_y};
        keeper.texture_coordinates[1] = {};
        keeper.color = 0;
    }
    for (auto remaining = removed->faces.size(); remaining != 0; --remaining) {
        auto* const face = removed->faces[remaining - 1];
        for (std::size_t slot = 0; slot != 3; ++slot) {
            if (face->vertices[slot] != removed) {
                continue;
            }
            remove_swapping_last(removed->faces, face);
            --removed->reference_count;
            face->vertices[slot] = kept;
            kept->faces.push_back(face);
            ++kept->reference_count;
        }
        for (std::size_t corner = 0; corner != 3; ++corner) {
            auto* const incident = face->edges[corner];
            auto* const first_end = incident->vtx[0];
            auto* const second_end = incident->vtx[1];
            ReducerVertex* far_end;
            if (first_end == removed) {
                if (second_end == kept) {
                    continue;
                }
                far_end = second_end;
            } else if (second_end == removed && first_end != kept) {
                far_end = first_end;
            } else {
                continue;
            }
            ReducerEdge* existing = nullptr;
            for (auto* const candidate : kept->edges) {
                auto* const candidate_first = candidate->vtx[0];
                ReducerVertex* endpoint;
                if (candidate_first == far_end) {
                    endpoint = far_end;
                } else if (candidate->vtx[1] == far_end) {
                    endpoint = candidate_first;
                } else {
                    continue;
                }
                ASSERT(endpoint == kept || candidate->vtx[1] == kept);
                existing = candidate;
                break;
            }
            if (existing != nullptr) {
                remove_swapping_last(incident->faces, face);
                if (--incident->refcnt == 0) {
                    remove_edge(incident);
                }
                face->edges[corner] = existing;
                existing->faces.push_back(face);
                ++existing->refcnt;
                continue;
            }
            remove_swapping_last(removed->edges, incident);
            --removed->reference_count;
            if (first_end == removed) {
                incident->vtx[0] = kept;
            } else {
                incident->vtx[1] = kept;
            }
            kept->edges.push_back(incident);
            ++kept->reference_count;
        }
    }
    for (auto* const face : kept->faces) {
        engine::triangle_normal(face->vertices[0]->vertex.position, face->vertices[1]->vertex.position, face->vertices[2]->vertex.position, face->normal);
        for (auto* const incident : face->edges) {
            if (incident->generation == generation) {
                continue;
            }
            incident->generation = generation;
            ASSERT(incident->refcnt > 0);
            auto const previous_cost = incident->cost;
            auto const cost = collapse_cost(incident);
            if (cost != previous_cost) {
                queue.update(incident, cost);
            }
        }
    }
}

engine::IntrusivePointer<engine::StandardMesh> BackgroundMeshReducer::build_result() {
    auto* const mesh = new engine::StandardMesh();
    engine::IntrusivePointer<engine::StandardMesh> result(mesh);
    remove_unused_vertices();
    ASSERT(vertex_pointers.size() < std::size_t(INT32_MAX));
    auto const vertex_total = static_cast<std::int32_t>(vertex_pointers.size());
    mesh->resize_vertices(vertex_total, false);
    for (std::int32_t index = 0; index != vertex_total; ++index) {
        auto* const vertex = vertex_pointers[static_cast<std::size_t>(index)];
        vertex->index = index;
        mesh->set_vertex(static_cast<std::uint32_t>(index), vertex->vertex);
    }
    auto const face_total = active_face_count;
    auto const* face = first_active_face;
    mesh->resize_node_entries(face_total, false);
    for (std::int32_t index = 0; index < face_total; ++index) {
        engine::StandardFace const entry(face->vertices[0]->index, face->vertices[1]->index, face->vertices[2]->index, face->material.get());
        mesh->set_node_entry(index, entry);
        face = face->next_active_face;
    }
    return result;
}

}

engine::IntrusivePointer<engine::StandardMesh> reduce_background_mesh(void const*, engine::JobState* job, engine::StandardMesh* mesh,
                                                              std::int32_t target_triangle_count) {
    engine::pump_job_progress(job, false);
    BackgroundMeshReducer reducer;
    reducer.build(mesh);
    while (reducer.active_face_count > target_triangle_count) {
        auto* const edge = reducer.queue.pop();
        if (edge == nullptr) {
            break;
        }
        ++reducer.generation;
        reducer.collapse(edge);
    }
    auto result = reducer.build_result();
    auto const detail_level = terrain_triangle_cache_size();
    if (detail_level >= 1) {
        auto* const object = result.get();
        object->apply_object_detail(detail_level, "Background");
        engine::pump_job_progress(job, false);
        object->reorder_vertices_by_first_use();
    }
    return result;
}

}
