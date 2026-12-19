#include "engine/autodesk/autodesk_loader.hpp"

#include "engine/autodesk/autodesk_reader.hpp"
#include "engine/job_state.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::autodesk {

template <typename Dispatch>
void AutodeskLoader::for_each_chunk(File& file, std::int64_t end, Dispatch&& dispatch) {
    for (auto position = file.tell(); position < end;) {
        position += dispatch(static_cast<ChunkId>(read_uint16(file)));
    }
    seek_to(file, end);
}

template <typename Key, typename ReadValue>
std::uint32_t AutodeskLoader::read_keys(File& file, std::vector<Key>& keys, ReadValue&& read_value) {
    auto const count = read_uint32(file);
    if (count == 0xffffffff) {
        throw_loader_exception("number out of bounds");
    }
    keys.resize(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto& key = keys[index];
        key.frame = read_uint32(file);
        auto const flags = read_uint16(file);
        key.flags = flags;
        read_spline_parameters(file, flags, key.spline);
        read_value(key);
    }
    return count;
}

std::uint32_t AutodeskLoader::read_light(File& file, Model_3DS*, Light_3DS& light) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    Vector3<float> position;
    read_vector(file, position);
    light.position = position;
    for_each_chunk(file, start + size - 2, [&](ChunkId id) -> std::uint32_t {
        switch (id) {
        case ChunkId::color_float: {
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            Vector3<float> color;
            read_vector(file, color);
            seek_to(file, chunk_start + chunk_size - 2);
            light.color = color;
            return chunk_size;
        }
        case ChunkId::spotlight: {
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            Vector3<float> target;
            read_vector(file, target);
            auto const hotspot = read_float(file);
            auto const falloff = read_float(file);
            seek_to(file, chunk_start + chunk_size - 2);
            light.spotlight = true;
            light.spot_target = target;
            light.hotspot = hotspot;
            light.falloff = falloff;
            return chunk_size;
        }
        case ChunkId::light_off: {
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            auto const enabled = read_byte(file) == 0;
            seek_to(file, chunk_start + chunk_size - 2);
            light.enabled = enabled;
            return chunk_size;
        }
        case ChunkId::light_attenuate: {
            auto const chunk_size = skip_chunk(file);
            light.attenuated = true;
            return chunk_size;
        }
        case ChunkId::light_inner_range:
        case ChunkId::light_outer_range:
        case ChunkId::light_multiplier: {
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            auto const value = read_float(file);
            seek_to(file, chunk_start + chunk_size - 2);
            if (id == ChunkId::light_inner_range) {
                light.inner_range = value;
            } else if (id == ChunkId::light_outer_range) {
                light.outer_range = value;
            } else {
                light.multiplier = value;
            }
            return chunk_size;
        }
        default:
            model_loader.log("Found unknown light chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return skip_chunk(file);
        }
    });
    return size;
}

std::uint32_t AutodeskLoader::read_camera(File& file, std::string const& name, Model_3DS& model) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    Vector3<float> position;
    read_vector(file, position);
    Vector3<float> target;
    read_vector(file, target);
    auto const roll = read_float(file);
    auto const lens = read_float(file);
    model.add_camera(std::make_unique<Camera_3DS>(name, position, target, roll, lens));
    for_each_chunk(file, start - 2 + size, [&](ChunkId id) {
        if (id != ChunkId::camera_see_cone && id != ChunkId::camera_ranges) {
            model_loader.log("Found unknown camera chunk id of 0x%0X", static_cast<std::uint32_t>(id));
        }
        return skip_chunk(file);
    });
    return size;
}

std::uint32_t AutodeskLoader::read_vertices(File& file, Model_3DS*, Mesh_3DS& mesh) const {
    auto const start = file.tell() - 2;
    auto const size = read_uint32(file);
    auto const count = read_uint16(file);
    mesh.set_vertex_count(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto& vertex = mesh.vertices[index];
        read_vector(file, vertex.position);
        vertex.texture_coordinate = {};
    }
    for_each_chunk(file, start + size, [&](ChunkId id) {
        model_loader.log(">>>>>> Ignoring unknown vertex chunk id of 0x%0X", static_cast<std::uint32_t>(id));
        return skip_chunk(file);
    });
    return size;
}

std::uint32_t AutodeskLoader::read_texture_coordinates(File& file, Model_3DS*, Mesh_3DS& mesh) const {
    auto const start = file.tell() - 2;
    auto const size = read_uint32(file);
    auto const count = read_uint16(file);
    if (count != 0) {
        std::int64_t const vertex_count = mesh.vertex_count;
        for (std::int64_t index = 0; index < count; ++index) {
            Vector2<float> coordinate;
            read_texture_coordinate(file, coordinate);
            if (index < vertex_count) {
                mesh.vertices[index].texture_coordinate = coordinate;
            }
        }
    }
    for_each_chunk(file, start + size, [&](ChunkId id) {
        model_loader.log(">>>>>> Ignoring unknown mapping coord chunk id of 0x%0X", static_cast<std::uint32_t>(id));
        return skip_chunk(file);
    });
    return size;
}

std::uint32_t AutodeskLoader::read_smoothing_groups(File& file, Model_3DS*, Mesh_3DS& mesh, std::uint32_t face_count) const {
    auto const start = file.tell() - 2;
    auto const size = read_uint32(file);
    for (std::uint32_t index = 0; index < face_count; ++index) {
        auto const group = read_uint32(file);
        mesh.faces[static_cast<std::int32_t>(index)].smoothing_group = group;
    }
    for_each_chunk(file, start + size, [&](ChunkId id) {
        model_loader.log(">>>>>>> Ignoring unknown smoothing chunk id of 0x%0X", static_cast<std::uint32_t>(id));
        return skip_chunk(file);
    });
    return size;
}

std::uint32_t AutodeskLoader::read_face_materials(File& file, Model_3DS& model, Mesh_3DS& mesh) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    NameBuffer name;
    read_name(file, name);
    auto const count = read_uint16(file);
    if (count != 0) {
        auto* material = model.find_material(name.data());
        for (auto remaining = count; remaining != 0; --remaining) {
            auto const index = read_uint16(file);
            if (index >= mesh.face_count) {
                model.set_error("Invalid face index");
                continue;
            }
            if (material != nullptr) {
                mesh.faces[index].material = material;
            }
        }
    }
    for_each_chunk(file, start - 2 + size, [&](ChunkId id) {
        model_loader.log(">>>>>>> Ignoring unknown face material sub-chunk id of 0x%0X", static_cast<std::uint32_t>(id));
        return skip_chunk(file);
    });
    return size;
}

std::uint32_t AutodeskLoader::read_faces(File& file, Model_3DS& model, Mesh_3DS& mesh) const {
    auto const start = file.tell() - 2;
    auto const size = read_uint32(file);
    auto const count = read_uint16(file);
    mesh.set_face_count(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto& face = mesh.faces[index];
        face.smoothing_group = 0;
        face.vertex_indices[0] = read_uint16(file);
        face.vertex_indices[1] = read_uint16(file);
        face.vertex_indices[2] = read_uint16(file);
        face.flags = read_uint16(file);
    }
    for_each_chunk(file, start + size, [&](ChunkId id) -> std::uint32_t {
        if (id == ChunkId::smooth_group) {
            model_loader.log(">>>>>> Reading SMOOTH GROUP chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_smoothing_groups(file, &model, mesh, count);
        }
        if (id == ChunkId::mesh_material_group) {
            model_loader.log(">>>>>> Reading MESH MAT GROUP chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_face_materials(file, model, mesh);
        }
        model_loader.log(">>>>>> Found unknown face chunk id of 0x%0X", static_cast<std::uint32_t>(id));
        return skip_chunk(file);
    });
    return size;
}

std::uint32_t AutodeskLoader::read_trimesh(File& file, Model_3DS& model, Mesh_3DS& mesh) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    for_each_chunk(file, start + size - 2, [&](ChunkId id) -> std::uint32_t {
        switch (id) {
        case ChunkId::point_array:
            model_loader.log(">>>>> Reading TRI VERTEXL chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_vertices(file, &model, mesh);
        case ChunkId::face_array:
            model_loader.log(">>>>> Reading TRI FACE chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_faces(file, model, mesh);
        case ChunkId::texture_vertices:
            model_loader.log(">>>>> Reading TRI MAPPINGCOORDS chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_texture_coordinates(file, &model, mesh);
        case ChunkId::mesh_matrix:
            model_loader.log(">>>>> Reading MESH MATRIX chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_mesh_matrix(file, mesh);
        case ChunkId::mesh_color: {
            model_loader.log(">>>>> Reading TRI VISIBLE chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            read_byte(file);
            seek_to(file, chunk_start + chunk_size - 2);
            return chunk_size;
        }
        default:
            model_loader.log(">>>>> Ignoring unknown trimesh chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return skip_chunk(file);
        }
    });
    return size;
}

std::uint32_t AutodeskLoader::read_object(File& file, Model_3DS& model) const {
    std::string name;
    auto const start = file.tell();
    auto const size = read_uint32(file);
    read_name(file, name);
    if (name.empty()) {
        model_loader.log(">>>> * Dummy Object found");
    }
    for_each_chunk(file, start - 2 + size, [&](ChunkId id) -> std::uint32_t {
        switch (id) {
        case ChunkId::triangle_object: {
            model_loader.log(">>>> Reading OBJ TRIMESH chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            MeshReference mesh(new Mesh_3DS{.name = name});
            auto const consumed = read_trimesh(file, model, *mesh);
            model.add_mesh(mesh);
            return consumed;
        }
        case ChunkId::direct_light: {
            model_loader.log(">>>> Reading OBJ LIGHT chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            auto light = std::make_unique<Light_3DS>(name);
            auto const consumed = read_light(file, &model, *light);
            model.add_light(std::move(light));
            return consumed;
        }
        case ChunkId::camera:
            model_loader.log(">>>> Reading OBJ CAMERA chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_camera(file, name, model);
        default:
            model_loader.log(">>>> Ignoring unknown object chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return skip_chunk(file);
        }
    });
    return size;
}

std::uint32_t AutodeskLoader::read_background(File& file) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    for_each_chunk(file, start + size - 2, [&](ChunkId id) -> std::uint32_t {
        if (id == ChunkId::color_float) {
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            Vector3<float> color;
            read_vector(file, color);
            seek_to(file, chunk_start + chunk_size - 2);
            return chunk_size;
        }
        if (id != ChunkId::linear_color_float) {
            model_loader.log("Found unknown background chunk id of 0x%0X", static_cast<std::uint32_t>(id));
        }
        return skip_chunk(file);
    });
    return size;
}

std::uint32_t AutodeskLoader::read_ambient(File& file, Model_3DS& model) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    for_each_chunk(file, start + size - 2, [&](ChunkId id) -> std::uint32_t {
        if (id != ChunkId::color_float) {
            model_loader.log("Found unknown ambient chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return skip_chunk(file);
        }
        auto const chunk_start = file.tell();
        auto const chunk_size = read_uint32(file);
        Vector3<float> color;
        read_vector(file, color);
        seek_to(file, chunk_start + chunk_size - 2);
        model.ambient_light = color;
        model.has_ambient_light = true;
        return chunk_size;
    });
    return size;
}

std::uint32_t AutodeskLoader::read_view(File& file) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    for (auto skipped = 0; skipped < 7; ++skipped) {
        read_uint16(file);
    }
    for_each_chunk(file, start + size - 2, [&](ChunkId id) {
        model_loader.log(">>>> Ignoring unknown view chunk id of 0x%0X", static_cast<std::uint32_t>(id));
        return skip_chunk(file);
    });
    return size;
}

std::uint32_t AutodeskLoader::read_map(File& file, Model_3DS*, TextureMap_3DS& map) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    for_each_chunk(file, start + size - 2, [&](ChunkId id) -> std::uint32_t {
        switch (id) {
        case ChunkId::map_name: {
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            NameBuffer name;
            read_name(file, name);
            seek_to(file, chunk_start + chunk_size - 2);
            map.set_file_name(name.data());
            return chunk_size;
        }
        case ChunkId::map_u_scale:
        case ChunkId::map_v_scale:
        case ChunkId::map_u_offset:
        case ChunkId::map_v_offset: {
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            auto const value = read_float(file);
            seek_to(file, chunk_start + chunk_size - 2);
            if (id == ChunkId::map_u_scale) {
                map.u_scale = value;
            } else if (id == ChunkId::map_v_scale) {
                map.v_scale = value;
            } else if (id == ChunkId::map_u_offset) {
                map.u_offset = value;
            } else {
                map.v_offset = value;
            }
            return chunk_size;
        }
        case ChunkId::material_bump_percent: {
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            std::int32_t const value = static_cast<std::int16_t>(read_uint16(file));
            seek_to(file, chunk_start + chunk_size - 2);
            map.bump_percent = static_cast<std::int16_t>(std::min(std::max(value, -999), 999));
            return chunk_size;
        }
        case ChunkId::int_percentage: {
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            auto const value = read_uint16(file);
            seek_to(file, chunk_start + chunk_size - 2);
            map.percent = std::min<std::uint16_t>(value, 100);
            return chunk_size;
        }
        default:
            model_loader.log(">>>>> Ignoring unknown map chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return skip_chunk(file);
        }
    });
    return size;
}

std::uint32_t AutodeskLoader::read_amount(File& file, Model_3DS*, std::uint16_t& amount) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    for_each_chunk(file, start + size - 2, [&](ChunkId id) -> std::int64_t {
        if (id == ChunkId::int_percentage) {
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            amount = read_uint16(file);
            seek_to(file, chunk_start + chunk_size - 2);
            return chunk_size;
        }
        auto const chunk_size = skip_chunk(file);
        model_loader.log(">>>>> Ignoring unknown amount of subchunk id of 0x%0X, Size: %d", id, chunk_size);
        return static_cast<std::int32_t>(chunk_size);
    });
    return size;
}

std::uint32_t AutodeskLoader::read_edit(File& file, Model_3DS& model) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    for_each_chunk(file, start + size - 2, [&](ChunkId id) -> std::uint32_t {
        switch (id) {
        case ChunkId::named_object:
            model_loader.log(">>> Reading EDIT OBJECT chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_object(file, model);
        case ChunkId::ambient_light:
            model_loader.log(">>> Reading EDIT AMBIENT chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_ambient(file, model);
        case ChunkId::material_entry:
            model_loader.log(">>> Reading EDIT MATERIAL chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_material(file, model);
        case ChunkId::master_scale: {
            model_loader.log(">>> Reading EDIT MASTERSCALE chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            auto const chunk_start = file.tell();
            auto const chunk_size = read_uint32(file);
            model.master_scale = read_float(file);
            seek_to(file, chunk_start + chunk_size - 2);
            return chunk_size;
        }
        case ChunkId::viewport_layout:
            model_loader.log(">>> Reading EDIT VIEW chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_view(file);
        case ChunkId::solid_background:
            model_loader.log(">>> Reading EDIT BACKGR chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_background(file);
        default:
            model_loader.log(">>> Ignoring unknown edit chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return skip_chunk(file);
        }
    });
    return size;
}

std::uint32_t AutodeskLoader::read_position_track(File& file, Model_3DS*, Node_3DS& node) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    node.position_flags = read_uint16(file);
    auto const first_unknown = read_uint32(file);
    auto const second_unknown = read_uint32(file);
    model_loader.log(">>>>> Unknown values: %d %d", first_unknown, second_unknown);
    read_keys(file, node.position_keys, [&](VectorKey_3DS& key) { read_vector(file, key.value); });
    seek_to(file, start + size - 2);
    return size;
}

std::uint32_t AutodeskLoader::read_rotation_track(File& file, Node_3DS& node) {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    node.rotation_flags = read_uint16(file);
    read_uint32(file);
    read_uint32(file);
    read_keys(file, node.rotation_keys, [&](RotationKey_3DS& key) {
        key.angle = read_float(file);
        read_vector(file, key.axis);
    });
    seek_to(file, start + size - 2);
    return size;
}

std::uint32_t AutodeskLoader::read_scale_track(File& file, Node_3DS& node) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    node.scale_flags = read_uint16(file);
    read_uint32(file);
    read_uint32(file);
    read_keys(file, node.scale_keys, [&](VectorKey_3DS& key) { read_vector(file, key.value); });
    seek_to(file, start + size - 2);
    return size;
}

std::uint32_t AutodeskLoader::read_object_node(File& file, Model_3DS& model, std::vector<Node_3DS*>& nodes) const {
    Node_3DS* node = nullptr;
    auto const start = file.tell();
    auto const size = read_uint32(file);
    if (nodes.size() > 0xffff) {
        throw_loader_exception("too many nodes");
    }
    auto node_id = static_cast<std::uint16_t>(nodes.size());
    for_each_chunk(file, start + size - 2, [&](ChunkId id) -> std::uint32_t {
        switch (id) {
        case ChunkId::node_header:
            model_loader.log(">>>> Reading KEYF HIERARCHY chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_node_header(file, model, nodes, NodeType::object, node);
        case ChunkId::instance_name:
            model_loader.log(">>>> Reading KEYF NODENAME chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return node != nullptr ? read_node_name(file, &model, node) : skip_chunk(file);
        case ChunkId::pivot:
            model_loader.log(">>>> Reading KEYF PIVOT chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return node != nullptr ? read_pivot(file, *node) : skip_chunk(file);
        case ChunkId::position_track_tag:
            model_loader.log(">>>> Reading KEYF POSTRACK chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return node != nullptr ? read_position_track(file, &model, *node) : skip_chunk(file);
        case ChunkId::rotation_track_tag:
            model_loader.log(">>>> Reading KEYF ROTTRACK chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return node != nullptr ? read_rotation_track(file, *node) : skip_chunk(file);
        case ChunkId::scale_track_tag:
            model_loader.log(">>>> Reading KEYF SCALETRACK chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return node != nullptr ? read_scale_track(file, *node) : skip_chunk(file);
        case ChunkId::node_id:
            model_loader.log(">>>> Reading KEYF NODEID chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_node_id(file, node_id);
        default:
            model_loader.log(">>>> Ignoring unknown keyframer object node subchunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return skip_chunk(file);
        }
    });
    if (node != nullptr) {
        node->node_id = node_id;
        nodes.push_back(node);
    }
    return size;
}

std::uint32_t AutodeskLoader::read_track_node(File& file, Model_3DS& model, std::vector<Node_3DS*>& nodes, NodeType type,
                                              char const* unknown_format) const {
    Node_3DS* node = nullptr;
    if (nodes.size() > 0xffff) {
        throw_loader_exception("too many nodes");
    }
    auto const start = file.tell();
    auto const size = read_uint32(file);
    auto node_id = static_cast<std::uint16_t>(nodes.size());
    for_each_chunk(file, start + size - 2, [&](ChunkId id) -> std::uint32_t {
        switch (id) {
        case ChunkId::node_header:
            return read_node_header(file, model, nodes, type, node);
        case ChunkId::position_track_tag:
            model_loader.log(">>>> Reading KEYF POSTRACK chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return node != nullptr ? read_position_track(file, &model, *node) : skip_chunk(file);
        case ChunkId::rotation_track_tag:
            model_loader.log(">>>> Reading KEYF ROTTRACK chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return node != nullptr ? read_rotation_track(file, *node) : skip_chunk(file);
        case ChunkId::scale_track_tag:
            model_loader.log(">>>> Reading KEYF SCALETRACK chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return node != nullptr ? read_scale_track(file, *node) : skip_chunk(file);
        case ChunkId::node_id:
            model_loader.log(">>>> Reading KEYF NODEID chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_node_id(file, node_id);
        default:
            model_loader.log(unknown_format, static_cast<std::uint32_t>(id));
            return skip_chunk(file);
        }
    });
    if (node != nullptr) {
        node->node_id = node_id;
        nodes.push_back(node);
    }
    return size;
}

std::uint32_t AutodeskLoader::read_keyframer(File& file, Model_3DS& model) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    std::vector<Node_3DS*> nodes;
    for_each_chunk(file, start + size - 2, [&](ChunkId id) -> std::uint32_t {
        switch (id) {
        case ChunkId::object_node_tag:
            model_loader.log(">>> Reading KEYF OBJECT NODE chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_object_node(file, model, nodes);
        case ChunkId::camera_node_tag:
            model_loader.log(">>> Reading KEYF CAMERA NODE chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_camera_node(file, model, nodes);
        case ChunkId::light_node_tag:
            model_loader.log(">>> Reading KEYF LIGHT NODE chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_light_node(file, model, nodes);
        default:
            model_loader.log(">>> Ignoring unknown keyframer chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return skip_chunk(file);
        }
    });
    return size;
}

std::uint32_t AutodeskLoader::read_main(File& file, Model_3DS& model) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    for_each_chunk(file, start + size - 2, [&](ChunkId id) -> std::uint32_t {
        if (id == ChunkId::keyframer_data) {
            model_loader.log(">> Reading KEYF chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_keyframer(file, model);
        }
        if (id == ChunkId::mesh_data) {
            model_loader.log(">> Reading EDIT chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            return read_edit(file, model);
        }
        if (id == ChunkId::m3d_version) {
            auto const chunk_size = skip_chunk(file);
            model_loader.log(">> Ignoring unknown main chunk id of 0x%0X, size: %d", id, chunk_size);
            return chunk_size;
        }
        model_loader.log(">> Ignoring unknown main chunk id of 0x%0X", static_cast<std::uint32_t>(id));
        return skip_chunk(file);
    });
    return size;
}

}
