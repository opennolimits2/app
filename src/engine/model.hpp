#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/node.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/standard_mesh.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace engine {
struct JobState;
struct Material;
struct Mutex;

struct ModelTextEntry {
    std::string first;
    std::string second;
    std::string third;
};

struct Model : RefObject {
    ~Model() override;

    std::vector<IntrusivePointer<RefObject>> materials;
    std::vector<IntrusivePointer<MeshBase>> meshes;
    std::vector<IntrusivePointer<Node>> nodes;
    std::vector<IntrusivePointer<RefObject>> lightmaps;
    FilePath source_path;
    double frame_rate = 0;
    std::vector<ModelTextEntry> text_entries;
    std::uint32_t ambient_color = 0xff000000;

    void add_material(RefObject* material, bool allow_duplicates);
    void replace_material(RefObject* previous, RefObject* replacement, bool insert_when_missing);
    void add_mesh(MeshBase* mesh);
    void add_node(Node* node);
    void add_lightmap(RefObject* lightmap);
    void update_material_list();
    void remove_unused_materials();
    void build_key_caches();
    bool time_range(double* minimum, double* maximum) const;
    double keyed_time_energy(bool* has_time, double frame_rate) const;
    bool estimate_frame_rate(double* frame_rate) const;
    bool material_uses_texture_coordinates(Material const* material, std::int32_t texture_set) const;
    void compact();
    std::size_t mesh_count() const;
    std::size_t material_count() const;
    IntrusivePointer<RefObject> material_reference(std::int32_t index) const;
    IntrusivePointer<MeshBase> mesh_reference(std::int32_t index) const;
    MeshBase* mesh_at(std::int32_t index) const;
    std::int32_t mesh_index(MeshBase const* mesh) const;
    std::int32_t material_index(RefObject const* material) const;
    void for_each_mesh(std::function<void(MeshBase&)> const& function) const;
    Material* material_at(std::int32_t index) const;
    void remove_mesh(std::int32_t index);
    void optimize_meshes(std::int32_t const* flags, Matrix4x3rm<float> const* pre_transform);
    void optimize_meshes(std::vector<IntrusivePointer<MeshBase>> const& selection, std::int32_t const* flags, Matrix4x3rm<float> const* pre_transform);
    bool mesh_has_scaling(MeshBase const* mesh) const;
    IntrusivePointer<Node> node_of_mesh(MeshBase const* mesh) const;
    bool has_meshes() const;
    std::int32_t node_count_of_mesh(MeshBase const* mesh) const;
    bool has_child_node(Node const* parent) const;
    bool is_bone_node(Node const* node) const;
    std::size_t lightmap_count() const;
    IntrusivePointer<RefObject> lightmap_reference(std::int32_t index) const;
    std::size_t node_count() const;
    Node* node_at(std::int32_t index) const;
    IntrusivePointer<Node> node_reference(std::int32_t index) const;
    void clear_node_key_frames();
    void compute_bounding_box(AxisAlignedBoundingBox* box, Matrix4x3rm<float> const* transform, double time);
    void remove_node(std::int32_t index, std::uint32_t flags);
    void merge_meshes();
    void merge_meshes(std::vector<IntrusivePointer<MeshBase>> const& selection);
    void append_model(Model* other);
    void rebuild_mesh_list();
    void remove_node_object(Node const* node);
    void remove_mesh_object(MeshBase const* mesh);
    void mark_skinned_mesh_nodes();
    IntrusivePointer<Node> create_mesh_node(MeshBase* mesh);
    void recreate_mesh_nodes(std::vector<IntrusivePointer<MeshBase>> const& selection);
    void remove_unattached_nodes();
    void convert_head_nodes_to_cameras(bool skip_z_rotation);
    IntrusivePointer<Material> find_scene_material(char const* name) const;
    void apply_scene_detail(std::int32_t level, char const* name) const;

private:
    void convert_head_node(std::int32_t index, bool skip_z_rotation);
    void bake_meshes(std::vector<IntrusivePointer<MeshBase>> const& selection, std::int32_t flags, Matrix4x3rm<float> const* pre_transform,
                     std::vector<IntrusivePointer<Node>>& used_nodes, std::vector<IntrusivePointer<StandardMesh>>& new_meshes);
    static void clone_mesh_for_node(MeshBase* mesh, Node* node, std::int32_t flags, Matrix4x3rm<float> const* pre_transform,
                                    std::vector<IntrusivePointer<StandardMesh>>& new_meshes);
};

IntrusivePointer<Model> create_model();
IntrusivePointer<Node> create_node();
Mutex& shared_render_resources_mutex();

}
