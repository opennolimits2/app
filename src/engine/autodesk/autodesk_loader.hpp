#pragma once

#include "engine/autodesk/autodesk_model.hpp"
#include "engine/autodesk/autodesk_reader.hpp"
#include "engine/autodesk/texture_map_3ds.hpp"
#include "engine/file.hpp"
#include "engine/model_loader.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine::autodesk {
struct AutodeskLoader {
    ModelLoader model_loader;

    static ModelReference load_model(JobState* job_state, File& file, bool verbose);

    std::uint32_t skip_chunk(File& file) const;
    std::uint32_t read_light(File& file, Model_3DS* model, Light_3DS& light) const;
    std::uint32_t read_camera(File& file, std::string const& name, Model_3DS& model) const;
    std::uint32_t read_vertices(File& file, Model_3DS* model, Mesh_3DS& mesh) const;
    std::uint32_t read_texture_coordinates(File& file, Model_3DS* model, Mesh_3DS& mesh) const;
    std::uint32_t read_smoothing_groups(File& file, Model_3DS* model, Mesh_3DS& mesh, std::uint32_t face_count) const;
    std::uint32_t read_face_materials(File& file, Model_3DS& model, Mesh_3DS& mesh) const;
    std::uint32_t read_faces(File& file, Model_3DS& model, Mesh_3DS& mesh) const;
    std::uint32_t read_mesh_matrix(File& file, Mesh_3DS& mesh) const;
    std::uint32_t read_trimesh(File& file, Model_3DS& model, Mesh_3DS& mesh) const;
    std::uint32_t read_object(File& file, Model_3DS& model) const;
    std::uint32_t read_background(File& file) const;
    std::uint32_t read_ambient(File& file, Model_3DS& model) const;
    std::uint32_t read_view(File& file) const;
    std::uint32_t read_material_name(File& file, Model_3DS* model, Material_3DS& material) const;
    std::uint32_t read_material_color(File& file, Model_3DS* model, Material_3DS& material, ChunkId color_chunk) const;
    std::uint32_t read_map(File& file, Model_3DS* model, TextureMap_3DS& map) const;
    std::uint32_t read_amount(File& file, Model_3DS* model, std::uint16_t& amount) const;
    std::uint32_t read_material(File& file, Model_3DS& model) const;
    std::uint32_t read_edit(File& file, Model_3DS& model) const;
    std::uint32_t read_node_name(File& file, Model_3DS* model, Node_3DS* node) const;
    static std::uint32_t read_node_header(File& file, Model_3DS& model, std::vector<Node_3DS*>& nodes, NodeType type, Node_3DS*& node);
    std::uint32_t read_position_track(File& file, Model_3DS* model, Node_3DS& node) const;
    static std::uint32_t read_rotation_track(File& file, Node_3DS& node);
    std::uint32_t read_scale_track(File& file, Node_3DS& node) const;
    std::uint32_t read_object_node(File& file, Model_3DS& model, std::vector<Node_3DS*>& nodes) const;
    std::uint32_t read_camera_node(File& file, Model_3DS& model, std::vector<Node_3DS*>& nodes) const;
    std::uint32_t read_light_node(File& file, Model_3DS& model, std::vector<Node_3DS*>& nodes) const;
    std::uint32_t read_keyframer(File& file, Model_3DS& model) const;
    std::uint32_t read_main(File& file, Model_3DS& model) const;
    std::uint32_t read_file(File& file, Model_3DS& model) const;

    std::uint32_t read_track_node(File& file, Model_3DS& model, std::vector<Node_3DS*>& nodes, NodeType type, char const* unknown_format) const;

private:
    template <typename Key, typename ReadValue>
    static std::uint32_t read_keys(File& file, std::vector<Key>& keys, ReadValue&& read_value);
    [[noreturn]] static void throw_loader_exception(char const* message);
    static std::uint8_t read_byte(File& file);
    static std::uint16_t read_uint16(File& file);
    static std::uint32_t read_uint32(File& file);
    static float read_float(File& file);
    static void read_vector(File& file, Vector3<float>& vector);
    static void read_texture_coordinate(File& file, Vector2<float>& coordinate);
    static void seek_to(File& file, std::int64_t position);
    static void read_name(File& file, NameBuffer& name);
    static void read_name(File& file, std::string& name);
    static void read_spline_parameters(File& file, std::uint16_t flags, SplineParameters_3DS& parameters);
    static Node_3DS* find_parent(std::vector<Node_3DS*> const& nodes, std::uint16_t parent_index);
    template <typename Dispatch>
    static void for_each_chunk(File& file, std::int64_t end, Dispatch&& dispatch);
    static float read_signed_unit(File& file);
    static float read_unit(File& file);
    static std::uint32_t read_pivot(File& file, Node_3DS& node);
    std::uint32_t read_node_id(File& file, std::uint16_t& node_id) const;
};
}
