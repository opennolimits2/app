#include "engine/autodesk/autodesk_loader.hpp"

#include "engine/autodesk/autodesk_reader.hpp"
#include "engine/autodesk/exception_3ds_loader.hpp"
#include "engine/file_decode_exception.hpp"
#include "engine/job_state.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::autodesk {
void AutodeskLoader::throw_loader_exception(char const* message) {
    throw Exception3DSLoader(std::string(message));
}

namespace {
enum class KeyParameterFlag {
    tension = 1u << 0,
    continuity = 1u << 1,
    bias = 1u << 2,
    ease_to = 1u << 3,
    ease_from = 1u << 4,
};

bool has_key_parameter(std::uint16_t flags, KeyParameterFlag flag) {
    return (flags & static_cast<std::uint16_t>(flag)) != 0;
}
}

float AutodeskLoader::read_signed_unit(File& file) {
    return clamped(read_float(file), -1.0f, 1.0f);
}

float AutodeskLoader::read_unit(File& file) {
    return unit_clamped(read_float(file));
}

std::uint32_t AutodeskLoader::read_pivot(File& file, Node_3DS& node) {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    Vector3<float> pivot;
    read_vector(file, pivot);
    node.pivot = pivot;
    seek_to(file, start + size - 2);
    return size;
}

std::uint32_t AutodeskLoader::read_node_id(File& file, std::uint16_t& node_id) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    auto const id = read_uint16(file);
    model_loader.log(">>>>> Id found: %d (%d)", id, node_id);
    seek_to(file, start + size - 2);
    node_id = id;
    return size;
}

std::uint8_t AutodeskLoader::read_byte(File& file) {
    auto const value = file.read_byte();
    if (value == -1) {
        throw_loader_exception("invalid file");
    }
    return static_cast<std::uint8_t>(value);
}

std::uint16_t AutodeskLoader::read_uint16(File& file) {
    std::uint16_t value = 0;
    if (!file.read_uint16(value)) {
        throw_loader_exception("invalid file");
    }
    return value;
}

std::uint32_t AutodeskLoader::read_uint32(File& file) {
    std::uint32_t value = 0;
    if (!file.read_uint32(value)) {
        throw_loader_exception("invalid file");
    }
    return value;
}

float AutodeskLoader::read_float(File& file) {
    float value = 0;
    if (!file.read_float(value)) {
        throw_loader_exception("invalid file");
    }
    return value;
}

void AutodeskLoader::read_vector(File& file, Vector3<float>& vector) {
    if (!file.read_float(vector.x) || !file.read_float(vector.y) || !file.read_float(vector.z)) {
        throw_loader_exception("invalid file");
    }
}

void AutodeskLoader::read_texture_coordinate(File& file, Vector2<float>& coordinate) {
    if (!file.read_float(coordinate.x) || !file.read_float(coordinate.y)) {
        throw_loader_exception("invalid file");
    }
}

void AutodeskLoader::seek_to(File& file, std::int64_t position) {
    if (!file.seek(position, SeekOrigin::begin)) {
        throw_loader_exception("invalid file");
    }
}

void AutodeskLoader::read_name(File& file, NameBuffer& name) {
    name[0] = static_cast<char>(read_byte(file));
    if (name[0] == 0) {
        return;
    }
    for (std::size_t index = 1;; ++index) {
        name[index] = static_cast<char>(read_byte(file));
        if (name[index] == 0 || index >= name.size() - 1) {
            name[index] = 0;
            return;
        }
    }
}

void AutodeskLoader::read_name(File& file, std::string& name) {
    for (auto character = read_byte(file); character != 0; character = read_byte(file)) {
        name.push_back(static_cast<char>(character));
    }
}

void AutodeskLoader::read_spline_parameters(File& file, std::uint16_t flags, SplineParameters_3DS& parameters) {
    parameters.tension = has_key_parameter(flags, KeyParameterFlag::tension) ? read_signed_unit(file) : 0.0f;
    parameters.continuity = has_key_parameter(flags, KeyParameterFlag::continuity) ? read_signed_unit(file) : 0.0f;
    parameters.bias = has_key_parameter(flags, KeyParameterFlag::bias) ? read_signed_unit(file) : 0.0f;
    parameters.ease_to = has_key_parameter(flags, KeyParameterFlag::ease_to) ? read_unit(file) : 0.0f;
    parameters.ease_from = has_key_parameter(flags, KeyParameterFlag::ease_from) ? read_unit(file) : 0.0f;
}

Node_3DS* AutodeskLoader::find_parent(std::vector<Node_3DS*> const& nodes, std::uint16_t parent_index) {
    if (parent_index == 0xffff) {
        return nullptr;
    }
    for (auto candidate = nodes.rbegin(); candidate != nodes.rend(); ++candidate) {
        auto const candidate_index = (*candidate)->parent_index;
        if (candidate_index == 0xffff || candidate_index < parent_index) {
            return *candidate;
        }
    }
    return nullptr;
}

std::uint32_t AutodeskLoader::skip_chunk(File& file) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    model_loader.log("readUnknownChunk: size=%d", size);
    seek_to(file, start + size - 2);
    return size;
}

std::uint32_t AutodeskLoader::read_mesh_matrix(File& file, Mesh_3DS& mesh) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    Matrix4x4<float> transformation;
    for (auto& column : transformation.columns) {
        column.x = read_float(file);
        column.y = read_float(file);
        column.z = read_float(file);
    }
    transformation.columns[3].w = 1;
    mesh.set_matrix(transformation);
    seek_to(file, start + size - 2);
    return size;
}

std::uint32_t AutodeskLoader::read_material_name(File& file, Model_3DS*, Material_3DS& material) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    NameBuffer name;
    read_name(file, name);
    if (name[0] != 0) {
        material.set_name(name.data());
    } else {
        model_loader.log(">>>>* No Material name found");
    }
    seek_to(file, start + size - 2);
    return size;
}

std::uint32_t AutodeskLoader::read_material_color(File& file, Model_3DS*, Material_3DS& material, ChunkId color_chunk) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    auto const end = start + size - 2;
    Color_3DS color;
    for (auto position = file.tell(); position < end;) {
        auto const id = static_cast<ChunkId>(read_uint16(file));
        if (id != ChunkId::color_24 && id != ChunkId::linear_color_24) {
            model_loader.log("Found unknown material color chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            position += skip_chunk(file);
            continue;
        }
        auto const chunk_start = file.tell();
        auto const chunk_size = read_uint32(file);
        auto const red = read_byte(file);
        auto const green = read_byte(file);
        auto const blue = read_byte(file);
        if (id == ChunkId::color_24) {
            color = {.red = red, .green = green, .blue = blue};
        }
        seek_to(file, chunk_start + chunk_size - 2);
        position += chunk_size;
    }
    if (color_chunk == ChunkId::material_ambient) {
        material.ambient = color;
        material.has_ambient = true;
    } else if (color_chunk == ChunkId::material_specular) {
        material.specular = color;
    } else if (color_chunk == ChunkId::material_diffuse) {
        material.diffuse = color;
    }
    seek_to(file, end);
    return size;
}

std::uint32_t AutodeskLoader::read_material(File& file, Model_3DS& model) const {
    MaterialReference material(new Material_3DS);
    auto const start = file.tell();
    auto const size = read_uint32(file);
    auto const end = start - 2 + size;
    auto read_percentage = [&](std::uint16_t& target) {
        std::uint16_t amount = 0;
        auto const consumed = read_amount(file, &model, amount);
        target = amount;
        return consumed;
    };
    auto read_texture = [&](void (Material_3DS::*assign)(TextureMapReference&)) {
        TextureMapReference map(new TextureMap_3DS{});
        auto const consumed = read_map(file, &model, *map);
        ((*material).*assign)(map);
        return consumed;
    };
    for (auto position = file.tell(); position < end;) {
        auto const id = static_cast<ChunkId>(read_uint16(file));
        std::uint32_t consumed = 0;
        switch (id) {
        case ChunkId::material_name:
            model_loader.log(">>>> Reading MAT NAME chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            consumed = read_material_name(file, &model, *material);
            break;
        case ChunkId::material_ambient:
            model_loader.log(">>>> Reading MAT AMBIENT chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            consumed = read_material_color(file, &model, *material, id);
            break;
        case ChunkId::material_diffuse:
            model_loader.log(">>>> Reading MAT DIFFUSE chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            consumed = read_material_color(file, &model, *material, id);
            break;
        case ChunkId::material_specular:
            model_loader.log(">>>> Reading MAT SPECULAR chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            consumed = read_material_color(file, &model, *material, id);
            break;
        case ChunkId::material_shininess:
            model_loader.log(">>>> Reading MAT SHININESS chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            consumed = read_percentage(material->shininess);
            break;
        case ChunkId::material_shininess_strength:
            model_loader.log(">>>> Reading MAT SHININESSSTRENGTH chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            consumed = read_percentage(material->shininess_strength);
            break;
        case ChunkId::material_transparency:
            model_loader.log(">>>> Reading MAT TRANSPARENCY chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            consumed = read_percentage(material->transparency);
            break;
        case ChunkId::material_two_sided:
            model_loader.log(">>>> Reading MAT TWOSIDED chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            material->two_sided = true;
            consumed = skip_chunk(file);
            break;
        case ChunkId::material_texture_map:
            model_loader.log(">>>> Reading MAT TEXTURE1MAP chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            consumed = read_texture(&Material_3DS::set_texture_map);
            break;
        case ChunkId::material_reflection_map:
            model_loader.log(">>>> Reading MAT REFLECTIONMAP chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            consumed = read_texture(&Material_3DS::set_reflection_map);
            break;
        case ChunkId::material_bump_map:
            model_loader.log(">>>> Reading MAT BUMPMAP chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            consumed = read_texture(&Material_3DS::set_bump_map);
            break;
        default:
            model_loader.log(">>>> Ignoring unknown material chunk id of 0x%0X", static_cast<std::uint32_t>(id));
            consumed = skip_chunk(file);
            break;
        }
        position += consumed;
    }
    model.add_material(material);
    seek_to(file, end);
    return size;
}

std::uint32_t AutodeskLoader::read_node_name(File& file, Model_3DS*, Node_3DS* node) const {
    auto const start = file.tell();
    auto const size = read_uint32(file);
    NameBuffer name;
    read_name(file, name);
    if (name[0] == 0) {
        model_loader.log(">>>>* Strange Instance name found");
    } else if (node != nullptr && (node->as_instance() != nullptr || node->as_dummy() != nullptr)) {
        node->set_name(std::string(name.data()));
    }
    seek_to(file, start + size - 2);
    return size;
}

std::uint32_t AutodeskLoader::read_node_header(File& file, Model_3DS& model, std::vector<Node_3DS*>& nodes, NodeType type, Node_3DS*& node) {
    std::string name;
    auto const start = file.tell();
    auto const size = read_uint32(file);
    read_name(file, name);
    auto* found = model.attach_node(name, type);
    node = found;
    read_uint32(file);
    auto const parent_index = read_uint16(file);
    if (found != nullptr) {
        found->parent_index = parent_index;
        found->parent = find_parent(nodes, parent_index);
    }
    seek_to(file, start - 2 + size);
    return size;
}

std::uint32_t AutodeskLoader::read_camera_node(File& file, Model_3DS& model, std::vector<Node_3DS*>& nodes) const {
    return read_track_node(file, model, nodes, NodeType::camera, ">>>> Ignoring unknown keyframer camera node subchunk id of 0x%0X");
}

std::uint32_t AutodeskLoader::read_light_node(File& file, Model_3DS& model, std::vector<Node_3DS*>& nodes) const {
    return read_track_node(file, model, nodes, NodeType::light, ">>>> Ignoring unknown keyframer light node subchunk id of 0x%0X");
}

std::uint32_t AutodeskLoader::read_file(File& file, Model_3DS& model) const {
    auto const start = file.tell();
    if (start + 13 > file.size()) {
        throw_loader_exception("invalid file size");
    }
    if (static_cast<ChunkId>(read_uint16(file)) != ChunkId::m3d_magic) {
        throw_loader_exception("invalid file header");
    }
    model_loader.log("> Found Main chunk id of %0X", static_cast<std::uint32_t>(ChunkId::m3d_magic));
    file.seek(start + 6, SeekOrigin::begin);
    if (static_cast<ChunkId>(read_uint16(file)) != ChunkId::m3d_version) {
        throw_loader_exception("unsupported file version");
    }
    if (read_uint32(file) <= 6) {
        throw_loader_exception("invalid version chunk");
    }
    if (read_byte(file) <= 1) {
        throw_loader_exception("unsupported version");
    }
    file.seek(start + 2, SeekOrigin::begin);
    return read_main(file, model);
}

ModelReference AutodeskLoader::load_model(JobState* job_state, File& file, bool verbose) {
    AutodeskLoader loader;
    ModelReference result(new Model_3DS());
    loader.model_loader.verbose = verbose;
    if (verbose) {
        loader.model_loader.file_path.assign(file.path());
    }
    result->set_file_path(file.path());
    if (!file.open_for_reading()) {
        job_state->add_error("Cannot open 3DS file");
        result.reset();
        return result;
    }
    try {
        loader.read_file(file, *result);
    } catch (Exception3DSLoader& exception) {
        job_state->add_path_error_formatted(file.path(), "Cannot load 3DS file: %s", exception.what());
        result.reset();
    }
    if (result) {
        std::string error;
        if (!result->validate(error)) {
            if (!error.empty()) {
                job_state->add_path_error_formatted(file.path(), "%s", error.c_str());
            }
            result.reset();
        }
    }
    file.close();
    return result;
}
}
