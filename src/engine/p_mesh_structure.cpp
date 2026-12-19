#include "engine/prog_mesh_creation.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/p_mesh_edge.hpp"
#include "engine/p_mesh_face.hpp"
#include "engine/p_mesh_vertex.hpp"
#include "engine/prog_mesh_collapse.hpp"
#include "engine/prog_mesh_corner.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vertex.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace engine {
void PMeshStructure::replace_adjacent_edge(PMeshFace* other, PMeshEdge* adjacent, PMeshVertex* from, PMeshVertex* to) {
    auto* const first_vertex = adjacent->vertices[0];
    auto* const second_vertex = adjacent->vertices[1];
    auto* neighbour = second_vertex == from ? first_vertex : nullptr;
    neighbour = first_vertex == from ? second_vertex : neighbour;
    other->remove_edge_slot(adjacent);
    std::erase(adjacent->faces, other);
    if (adjacent->faces.empty()) {
        unlink_and_delete(adjacent);
    }
    PMeshEdge* connected = nullptr;
    for (auto* const candidate : active_edges) {
        if (candidate->deleted) {
            continue;
        }
        if (candidate->vertices[0] != neighbour && candidate->vertices[1] != neighbour) {
            continue;
        }
        if (candidate->vertices[0] != to && candidate->vertices[1] != to) {
            continue;
        }
        connected = candidate;
        break;
    }
    if (connected != nullptr) {
        connected->faces.push_back(other);
    } else {
        connected = add_edge(neighbour, to, other, true);
        to->edges.push_back(connected);
        neighbour->edges.push_back(connected);
    }
    other->insert_edge_slot(connected);
}

void PMeshStructure::retarget_faces(PMeshFace const* face, PMeshVertex* from, PMeshVertex* to, std::uint32_t to_index, std::uint16_t to_value,
                                    std::uint16_t from_value, ProgMeshCollapse* collapse) {
    auto* const owner = face->owner;
    auto remaining = static_cast<std::int64_t>(static_cast<std::uint32_t>(from->faces.size()));
    for (;;) {
        auto const previous = remaining;
        auto const position = remaining - 1;
        auto* const other = from->faces[static_cast<std::uint32_t>(position)];
        if (other->vertices[2] != to && other->vertices[1] != to && other->vertices[0] != to) {
            auto const other_corner = other->corner_index(from);
            if (other->owner == owner && other->corner_values[static_cast<std::size_t>(other_corner)] == from_value) {
                retarget_face(other, other_corner, from, to, to_index, to_value, collapse);
            }
        }
        if (previous <= 1) {
            return;
        }
        remaining = position;
    }
}

void PMeshStructure::collapse_edge(void const*, PMeshEdge* edge, PMeshVertex* from, PMeshVertex* to, ProgMeshCollapse* collapse) {
    from->clear_cost_validity();
    update_edge_corners(edge, from);
    if (signed_count(edge->faces) >= 1) {
        auto count = static_cast<std::int64_t>(static_cast<std::uint32_t>(edge->faces.size()));
        for (;;) {
            auto const previous_count = count;
            auto* const face = edge->faces[static_cast<std::uint32_t>(count - 1)];
            auto const to_corner = face->corner_index(to);
            auto const from_corner = face->corner_index(from);
            if (signed_count(from->faces) >= 1) {
                auto const to_index = static_cast<std::uint32_t>(face->vertex_indices[static_cast<std::size_t>(to_corner)]);
                auto const to_value = face->corner_values[static_cast<std::size_t>(to_corner)];
                auto const from_value = face->corner_values[static_cast<std::size_t>(from_corner)];
                retarget_faces(face, from, to, to_index, to_value, from_value, collapse);
            }
            retire_face(edge, face, from, to, collapse);
            if (previous_count <= 1) {
                break;
            }
            count = previous_count - 1;
        }
    }
    from->detach_edges();
    from->removed = true;
    to->clear_cost_validity();
}

PMeshFace* PMeshStructure::allocate_face() {
    if (!released_faces.empty()) {
        auto* const face = released_faces.back();
        released_faces.pop_back();
        return face;
    }
    if (face_remaining == 0) {
        auto const count = face_chunk_size;
        auto new_chunk = std::make_unique<PMeshFace[]>(count);
        for (std::size_t index = 0; index != count; ++index) {
            auto& face = new_chunk[index];
            face.vertices = {};
            face.vertex_indices = {-1, -1, -1};
            face.corner_values = {};
            face.edges = {};
            face.owner = nullptr;
            face.sub_object_face = -1;
        }
        auto* const chunk = face_blocks.emplace_back(std::move(new_chunk)).get();
        face_remaining = count - 1;
        return chunk;
    }
    ASSERT(!face_blocks.empty());
    auto* const face = face_blocks.back().get() + (face_chunk_size - face_remaining);
    --face_remaining;
    return face;
}

namespace {
constexpr float FLOAT_MAXIMUM = 3.40282347e+38f;

constexpr float UNIT_LENGTH_THRESHOLD = 0x1p-22f;

std::uint64_t exact_count_bits(std::vector<PMeshFace*> const& vector) {
    return static_cast<std::uint64_t>(vector.size()) & 0xffffffffULL;
}

struct UnitDirection {
    float x;
    float y;
    float z;
};
}

bool PMeshStructure::find_corner_match(PMeshVertex const* vertex, PMeshFace const* face, PMeshEdge const* edge, float* cost, std::int32_t* index,
                                       std::uint16_t* corner_value) const {
    *index = -1;
    *corner_value = 0;
    *cost = FLOAT_MAXIMUM;
    auto const corner = face->corner_index(vertex);
    if (signed_count(edge->faces) < 1) {
        return false;
    }
    auto found = false;
    auto const own_index = face->vertex_indices[static_cast<std::size_t>(corner)];
    auto const* const owner = face->owner;
    auto const count = static_cast<std::uint32_t>(signed_count(edge->faces));
    for (std::uint32_t position = 0; position != count; ++position) {
        auto const* const other = edge->faces[position];
        if (owner != other->owner) {
            continue;
        }
        auto const other_corner = other->corner_index(vertex);
        auto const other_index = other->vertex_indices[static_cast<std::size_t>(other_corner)];
        auto const other_value = other->corner_values[static_cast<std::size_t>(other_corner)];
        Vertex first_record;
        Vertex second_record;
        owner->mesh->get_vertex(static_cast<std::int32_t>(own_index), &first_record);
        owner->mesh->get_vertex(static_cast<std::int32_t>(other_index), &second_record);
        auto const tolerance_value = tolerance;
        if (!(std::fabs(first_record.texture_coordinates[0].x - second_record.texture_coordinates[0].x) < tolerance_value)) {
            continue;
        }
        if (!(std::fabs(first_record.texture_coordinates[0].y - second_record.texture_coordinates[0].y) < tolerance_value)) {
            continue;
        }
        if (!(std::fabs(first_record.texture_coordinates[1].x - second_record.texture_coordinates[1].x) < tolerance_value)) {
            continue;
        }
        if (!(std::fabs(first_record.texture_coordinates[1].y - second_record.texture_coordinates[1].y) < tolerance_value)) {
            continue;
        }
        auto dot = face->normal.y * other->normal.y;
        dot = face->normal.x * other->normal.x + dot;
        dot = face->normal.z * other->normal.z + dot;
        auto const scaled = (1.0001 - static_cast<double>(dot)) * 0.5;
        auto candidate = static_cast<float>(scaled);
        candidate = candidate * 0.01f + 0.0f;
        if (!(candidate < *cost)) {
            continue;
        }
        *cost = candidate;
        *index = static_cast<std::int32_t>(other_index);
        found = true;
        *corner_value = other_value;
    }
    return found;
}

float PMeshStructure::edge_cost_term(PMeshEdge const* edge, PMeshVertex const* from, PMeshVertex const* to, std::size_t shared_count,
                                     std::vector<PMeshFace*> const* shared, float side_weight, double edge_length) const {
    auto has_boundary_edge = false;
    auto const from_edge_count = signed_count(from->edges);
    if (from_edge_count >= 1) {
        for (std::uint32_t position = 0; position != static_cast<std::uint32_t>(from_edge_count); ++position) {
            if (exact_count_bits(from->edges[position]->faces) == 1) {
                has_boundary_edge = true;
                break;
            }
        }
    }
    double accumulated = 0;
    if (has_boundary_edge) {
        if (signed_count(edge->faces) >= 2) {
            accumulated = cost_weights[0];
        } else {
            auto const delta_x = to->position.x - from->position.x;
            auto const delta_y = to->position.y - from->position.y;
            auto const delta_z = to->position.z - from->position.z;
            auto squared = delta_y * delta_y;
            squared = delta_x * delta_x + squared;
            squared = delta_z * delta_z + squared;
            auto const length = std::sqrt(squared);
            UnitDirection base = {.x = 0, .y = 0, .z = 0};
            if (!(length < UNIT_LENGTH_THRESHOLD)) {
                auto const inverse = 1.0f / length;
                base.x = delta_x * inverse;
                base.y = delta_y * inverse;
                base.z = delta_z * inverse;
            }
            accumulated = cost_weights[1];
            auto const edge_count = static_cast<std::uint32_t>(from_edge_count);
            for (std::uint32_t position = 0; position != edge_count; ++position) {
                auto const* const candidate = from->edges[position];
                if (exact_count_bits(candidate->faces) != 1) {
                    continue;
                }
                auto const* const first_vertex = candidate->vertices[0];
                if (first_vertex == to) {
                    continue;
                }
                auto const* second_vertex = candidate->vertices[1];
                if (second_vertex == to) {
                    continue;
                }
                auto const* other = second_vertex == from ? first_vertex : static_cast<PMeshVertex const*>(nullptr);
                other = first_vertex == from ? second_vertex : other;
                auto const other_x = other->position.x - from->position.x;
                auto const other_y = other->position.y - from->position.y;
                auto const other_z = other->position.z - from->position.z;
                auto other_squared = other_y * other_y;
                other_squared = other_x * other_x + other_squared;
                other_squared = other_z * other_z + other_squared;
                auto const other_length = std::sqrt(other_squared);
                UnitDirection direction = {.x = 0, .y = 0, .z = 0};
                if (!(other_length < UNIT_LENGTH_THRESHOLD)) {
                    auto const inverse = 1.0f / other_length;
                    direction.x = other_x * inverse;
                    direction.y = other_y * inverse;
                    direction.z = other_z * inverse;
                }
                auto dot = base.y * direction.y;
                dot = direction.x * base.x + dot;
                dot = direction.z * base.z + dot;
                auto value = cost_weights[2] + static_cast<double>(dot);
                value = cost_weights[3] * value;
                accumulated = value < accumulated ? accumulated : value;
            }
        }
    } else {
        if (exact_count_bits(from->faces) != 0 && shared_count != 0) {
            auto const face_count = static_cast<std::uint32_t>(from->faces.size());
            auto const* const shared_first = shared->data();
            for (std::uint32_t face_position = 0; face_position != face_count; ++face_position) {
                auto const* const face = from->faces[face_position];
                for (std::size_t shared_position = 0; shared_position != shared_count; ++shared_position) {
                    auto const* const other = shared_first[shared_position];
                    if (other == face) {
                        continue;
                    }
                    auto dot = face->normal.y * other->normal.y;
                    dot = face->normal.x * other->normal.x + dot;
                    dot = face->normal.z * other->normal.z + dot;
                    auto value = cost_weights[4] - static_cast<double>(dot);
                    value = cost_weights[5] * value;
                    accumulated = value > accumulated ? value : accumulated;
                }
            }
        }
    }
    auto scaled = std::pow(edge_length, 2.2) * accumulated;
    auto const factor = static_cast<double>(side_weight) * cost_weights[6] + 1.0;
    scaled = scaled * factor;
    scaled = scaled + 0.0;
    return static_cast<float>(scaled);
}

void PMeshStructure::compute_side_cost(PMeshEdge* edge, bool second_side) const {
    auto* const vertex = edge->vertices[second_side ? 1 : 0];
    auto best_cost = 0.0f;
    auto result = true;
    auto const face_count = signed_count(vertex->faces);
    if (face_count >= 1) {
        auto const edge_face_count = static_cast<std::int64_t>(signed_count(edge->faces));
        for (std::int64_t position = 0; position < face_count; ++position) {
            auto const* const face = vertex->faces[position];
            if (face->uses_edge(edge)) {
                result = true;
            } else {
                auto matched = false;
                if (edge_face_count > 0) {
                    auto const corner = face->corner_index(vertex);
                    for (std::int64_t edge_position = 0; edge_position < edge_face_count;) {
                        auto const* const other = edge->faces[edge_position];
                        if (face != other) {
                            auto const other_corner = other->corner_index(vertex);
                            matched = face->owner == other->owner &&
                                      face->corner_values[static_cast<std::size_t>(corner)] == other->corner_values[static_cast<std::size_t>(other_corner)];
                        }
                        ++edge_position;
                        if (matched) {
                            break;
                        }
                    }
                }
                if (matched) {
                    result = true;
                } else {
                    float cost = 0;
                    std::int32_t index = 0;
                    std::uint16_t corner_value = 0;
                    result = find_corner_match(vertex, face, edge, &cost, &index, &corner_value);
                    if (result && cost > best_cost) {
                        best_cost = cost;
                    }
                }
            }
            if (!result) {
                break;
            }
        }
    } else {
        best_cost = 0.0f;
        result = true;
    }
    if (!second_side) {
        edge->side_valid[0] = result;
        edge->side_costs[0] = best_cost;
    } else {
        edge->side_valid[1] = result;
        edge->side_costs[1] = best_cost;
    }
}

float PMeshStructure::collapse_cost(PMeshEdge const* edge, std::vector<PMeshFace*>* shared, bool* collapse_to_first) const {
    auto const* const first = edge->vertices[0];
    auto const* const second = edge->vertices[1];
    auto const delta_x = first->position.x - second->position.x;
    auto const delta_y = first->position.y - second->position.y;
    auto const delta_z = first->position.z - second->position.z;
    auto squared = delta_y * delta_y;
    squared = delta_x * delta_x + squared;
    auto const first_count = static_cast<std::uint64_t>(first->faces.size());
    auto const second_count = static_cast<std::uint64_t>(second->faces.size());
    auto const total = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(second_count)) + static_cast<std::int64_t>(static_cast<std::int32_t>(first_count)));
    auto const shared_size = static_cast<std::uint64_t>(shared->size());
    if (total > shared_size) {
        shared->resize(total);
    }
    squared = delta_z * delta_z + squared;
    std::uint64_t merged = 0;
    float length;
    if (static_cast<std::int32_t>(first_count) >= 1) {
        merged = static_cast<std::uint32_t>(first_count);
        for (std::uint64_t position = 0; position != merged; ++position) {
            (*shared)[position] = first->faces[position];
        }
        length = std::sqrt(squared);
    } else {
        length = std::sqrt(squared);
    }
    if (static_cast<std::int32_t>(second_count) >= 1) {
        auto const second_total = static_cast<std::uint32_t>(second_count);
        for (std::uint64_t position = 0; position != second_total; ++position) {
            auto* const face = second->faces[position];
            auto* const storage = shared->data();
            auto const known = merged;
            auto present = false;
            for (std::uint64_t search = 0; search != known; ++search) {
                if (storage[search] == face) {
                    present = true;
                    break;
                }
            }
            if (!present) {
                storage[merged] = face;
                ++merged;
            }
        }
    }
    auto const edge_length = static_cast<double>(length);
    float first_cost = FLOAT_MAXIMUM;
    float second_cost = FLOAT_MAXIMUM;
    if (edge->side_valid[0] != 0) {
        first_cost = edge_cost_term(edge, first, second, merged, shared, edge->side_costs[0], edge_length);
        if (edge->side_valid[1] != 0) {
            second_cost = edge_cost_term(edge, second, first, merged, shared, edge->side_costs[1], edge_length);
        }
    } else if (edge->side_valid[1] != 0) {
        second_cost = edge_cost_term(edge, second, first, merged, shared, edge->side_costs[1], edge_length);
    }
    *collapse_to_first = !(first_cost < second_cost);
    return first_cost < second_cost ? first_cost : second_cost;
}

void PMeshStructure::find_cheapest_edge(PMeshEdge** cheapest, bool* collapse_to_first) {
    PMeshEdge* best = nullptr;
    auto best_collapses_to_first = false;
    if (!active_edges.empty()) {
        auto best_cost = FLOAT_MAXIMUM;
        for (auto* const edge : active_edges) {
            if (!edge->cost_valid) {
                compute_side_cost(edge, false);
                compute_side_cost(edge, true);
                if (edge->side_valid[0] != 0 || edge->side_valid[1] != 0) {
                    bool direction;
                    auto const cost = collapse_cost(edge, &shared_faces, &direction);
                    edge->cost = cost;
                    edge->collapse_to_first = direction;
                }
                edge->cost_valid = true;
            }
            if (edge->side_valid[0] == 0 && edge->side_valid[1] == 0) {
                continue;
            }
            auto const cost = edge->cost;
            if (!(cost < best_cost)) {
                continue;
            }
            best_collapses_to_first = edge->collapse_to_first;
            best_cost = cost;
            best = edge;
        }
    }
    *cheapest = best;
    *collapse_to_first = best_collapses_to_first;
}

void PMeshStructure::update_edge_corners(PMeshEdge* edge, PMeshVertex* vertex) const {
    auto const face_count = signed_count(vertex->faces);
    if (face_count < 1) {
        return;
    }
    for (std::int64_t position = 0; position < face_count; ++position) {
        auto* const face = vertex->faces[position];
        auto result = true;
        if (!face->uses_edge(edge)) {
            auto const corner = face->corner_index(vertex);
            auto matched = false;
            auto const edge_face_count = static_cast<std::int64_t>(signed_count(edge->faces));
            if (edge_face_count >= 1) {
                auto const* const edge_faces = edge->faces.data();
                for (std::int64_t edge_position = 0; edge_position < edge_face_count;) {
                    auto const* const other = edge_faces[edge_position];
                    if (face != other) {
                        auto const other_corner = other->corner_index(vertex);
                        matched = face->owner == other->owner &&
                                  face->corner_values[static_cast<std::size_t>(corner)] == other->corner_values[static_cast<std::size_t>(other_corner)];
                    }
                    ++edge_position;
                    if (matched) {
                        break;
                    }
                }
            }
            result = matched;
            if (!matched) {
                float cost = 0;
                std::int32_t index = 0;
                std::uint16_t corner_value = 0;
                result = find_corner_match(vertex, face, edge, &cost, &index, &corner_value);
                face->vertex_indices[static_cast<std::size_t>(corner)] = index;
                face->corner_values[static_cast<std::size_t>(corner)] = corner_value;
            }
        }
        if (!result) {
            break;
        }
    }
}

void PMeshStructure::delete_edge(PMeshEdge* edge) {
    ASSERT(!edge->deleted);
    ASSERT(edge->vertices[0] == nullptr);
    ASSERT(edge->vertices[1] == nullptr);
    ASSERT(edge->faces.empty());
    edge->deleted = true;
    auto const edge_index = edge->index;
    auto const position = static_cast<std::int64_t>(edge_index);
    auto const count = static_cast<std::uint64_t>(active_edges.size());
    ASSERT(count > static_cast<std::uint64_t>(position));
    ASSERT(active_edges[position] == edge);
    if (static_cast<std::uint64_t>(position) + 1 != count) {
        auto* const last_edge = active_edges.back();
        active_edges[position] = last_edge;
        last_edge->index = edge_index;
    }
    active_edges.pop_back();
    edge->index = -1;
    edge_pool.release(edge);
}

PMeshEdge* PMeshStructure::add_edge(PMeshVertex* first_vertex, PMeshVertex* second_vertex, PMeshFace* face, bool active) {
    auto* const edge = edge_pool.allocate();
    edge->vertices[0] = first_vertex;
    edge->vertices[1] = second_vertex;
    edge->faces.clear();
    if (face != nullptr) {
        edge->faces.push_back(face);
    }
    edge->deleted = false;
    edge->side_costs[0] = 0;
    edge->side_costs[1] = 0;
    edge->active = active;
    edge->cost = -1.0f;
    edge->collapse_to_first = false;
    edge->cost_valid = false;
    edge->side_valid[0] = 0;
    edge->side_valid[1] = 0;
    if (active) {
        ASSERT(active_edges.size() < INT32_MAX - 1);
        edge->index = static_cast<std::int32_t>(active_edges.size());
        active_edges.push_back(edge);
        return edge;
    }
    edge->index = -1;
    inactive_edges.push_back(edge);
    return edge;
}
}
