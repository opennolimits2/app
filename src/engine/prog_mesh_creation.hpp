#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/p_mesh_edge.hpp"
#include "engine/p_mesh_face.hpp"
#include "engine/p_mesh_vertex.hpp"
#include "engine/prog_mesh_lod_settings.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct PMeshEdge;
struct PMeshVertex;
struct PMeshFace;
struct ProgMeshCollapse;
struct ProgMeshGroup;
struct ProgMeshSubObject;

template <typename Element>
struct PMeshPool {
    std::size_t chunk_size = 0;
    std::size_t remaining = 0;
    std::vector<std::unique_ptr<Element[]>> chunks;
    std::vector<Element*> free_elements;

    Element* allocate();
    void release(Element* element) {
        free_elements.push_back(element);
    }
};

struct PMeshStructure {
    std::array<double, 7> cost_weights = {};
    float tolerance = 0;
    std::vector<PMeshEdge*> inactive_edges;
    PMeshPool<PMeshEdge> edge_pool;
    std::vector<PMeshEdge*> active_edges;
    PMeshVertex* vertex_list = nullptr;
    PMeshPool<PMeshVertex> vertex_pool;
    std::size_t face_chunk_size = 0;
    std::size_t face_remaining = 0;
    std::vector<std::unique_ptr<PMeshFace[]>> face_blocks;
    std::vector<PMeshFace*> released_faces;
    std::vector<PMeshFace*> shared_faces;

    PMeshEdge* add_edge(PMeshVertex* first_vertex, PMeshVertex* second_vertex, PMeshFace* face, bool active);
    void delete_edge(PMeshEdge* edge);
    bool find_corner_match(PMeshVertex const* vertex, PMeshFace const* face, PMeshEdge const* edge, float* cost, std::int32_t* index, std::uint16_t* corner_value) const;
    float edge_cost_term(PMeshEdge const* edge, PMeshVertex const* from, PMeshVertex const* to, std::size_t shared_count,
                         std::vector<PMeshFace*> const* shared, float side_weight, double edge_length) const;
    void compute_side_cost(PMeshEdge* edge, bool second_side) const;
    float collapse_cost(PMeshEdge const* edge, std::vector<PMeshFace*>* shared, bool* collapse_to_first) const;
    void find_cheapest_edge(PMeshEdge** cheapest, bool* collapse_to_first);
    void update_edge_corners(PMeshEdge* edge, PMeshVertex* vertex) const;
    void collapse_edge(void const* unused, PMeshEdge* edge, PMeshVertex* from, PMeshVertex* to, ProgMeshCollapse* collapse);
    void retarget_faces(PMeshFace const* face, PMeshVertex* from, PMeshVertex* to, std::uint32_t to_index, std::uint16_t to_value, std::uint16_t from_value,
                        ProgMeshCollapse* collapse);
    void retarget_face(PMeshFace* other, std::int64_t other_corner, PMeshVertex* from, PMeshVertex* to, std::uint32_t to_index, std::uint16_t to_value,
                       ProgMeshCollapse* collapse);
    void replace_adjacent_edge(PMeshFace* other, PMeshEdge* adjacent, PMeshVertex* from, PMeshVertex* to);
    void unlink_and_delete(PMeshEdge* edge);
    PMeshFace* allocate_face();
    void retire_face(PMeshEdge*& edge, PMeshFace* face, PMeshVertex* from, PMeshVertex* to, ProgMeshCollapse* collapse);
};

struct File;
struct FilePath;
struct JobState;
struct Model;
struct ProgMeshObject;

struct ProgMeshCreation {
    std::array<double, 7> cost_weights = {};
    float tolerance = 0;
    IntrusivePointer<ProgMeshObject> object;
    std::unique_ptr<PMeshStructure> structure;
    bool converted = false;
    bool verbose = false;
    std::vector<std::string> kept_names;
    ProgMeshLodSettings lod_settings;

    explicit ProgMeshCreation(bool verbose_logging);
    ~ProgMeshCreation();
    void reset();
    bool write(JobState* job_state, File* file) const;
    void add_kept_name(char const* name);
    void clear_kept_names();
    bool prepare_levels(JobState* job_state, FilePath const* path);
    bool collapse_next_edge();
    void create(JobState* job_state, Model* model, Matrix4x3rm<float> const* transform);
    void build_structure(ProgMeshObject* converted_object);
    void release_object();
    void clear_progress();
    bool group_is_kept(Model* model, ProgMeshGroup const* group) const;
    void log_vertex_phase(std::uint32_t start) const;
    std::unique_ptr<PMeshStructure> create_structure() const;
};
}
