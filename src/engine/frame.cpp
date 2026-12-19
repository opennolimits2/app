#include "engine/dbo_format.hpp"

#include "engine/dbo_conversion.hpp"
#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vertex.hpp"

#include <algorithm>
#include <cstdint>
#include <string>

namespace engine {
namespace {
constexpr std::uint32_t triangle_list_primitive_type = 4;

constexpr std::uint32_t three_texture_sets_format = 0x352;

constexpr std::uint32_t THREE_TEXTURE_SETS_SIZE = 0x34;

constexpr std::uint32_t seven_texture_sets_format = 0x752;

constexpr std::uint32_t SEVEN_TEXTURE_SETS_SIZE = 0x54;

constexpr std::uint32_t double_sided_flag = 0x80;

constexpr std::uint32_t alpha_blended_flag = 0x1;

constexpr std::uint32_t alpha_tested_flag = 0x2;

void configure_material(Material* material, dboformat::Mesh const* mesh, DboModelOptions const* options) {
    if (mesh->default_material) {
        material->set_name_text("default");
    } else {
        std::string material_name;
        if (!mesh->textures.empty()) {
            std::string file_name = mesh->textures.front().name;
            auto const separator = file_name.find_last_of("/\\");
            if (separator != std::string::npos) {
                file_name.erase(0, separator + 1);
            }
            if (!file_name.empty()) {
                material_name = file_name;
                FilePath path(file_name);
                material->set_texture_moved(path);
            }
        }
        if (material_name.empty()) {
            material_name.assign("default");
        }
        material->set_name(material_name);
        log_verbose("Material %s: Cull=%d Alphatestvalue=%d\n", material_name.c_str(), mesh->cull, mesh->alpha_test_value);
        material->color = 0xffffffff;
        material->set_specular(0xff000000, 0x4d);
        if (!mesh->cull) {
            material->flags |= double_sided_flag;
        }
        if (mesh->transparency) {
            material->flags |= options->alpha_blended_transparency ? alpha_blended_flag : alpha_tested_flag;
        }
    }
}
}

void dboformat::Frame::convert(Model* model, DboModelOptions const* options) {
    auto standard_mesh = create_standard_mesh();
    standard_mesh->set_name(name);
    model->add_mesh(standard_mesh.get());
    auto node = model->create_mesh_node(standard_mesh.get());
    if (static_cast<std::uint64_t>(mesh->fvf_size * mesh->vertex_count) != mesh->vertex_data.size()) {
        MeshConversionDBO::throw_import_exception("invalid vertex data");
    }
    auto material = Material::create();
    material->reset();
    configure_material(material.get(), mesh.get(), options);
    log_verbose("DBO FVF: %d\n", mesh->fvf);
    auto const supported_format = (mesh->fvf == three_texture_sets_format && mesh->fvf_size == THREE_TEXTURE_SETS_SIZE) ||
                                  (mesh->fvf == seven_texture_sets_format && mesh->fvf_size == SEVEN_TEXTURE_SETS_SIZE);
    if (!supported_format) {
        MeshConversionDBO::throw_import_exception("unsupported FVF");
    }
    mesh->convert_vertices(standard_mesh.get(), options);
    log_verbose("Verts: %d\n", mesh->vertex_count);
    log_verbose("Indices: %d\n", mesh->index_count);
    log_verbose("Prims: %d %d %d\n", mesh->primitive_type, mesh->draw_vertex_count, mesh->draw_primitive_count);
    if (mesh->primitive_type != triangle_list_primitive_type) {
        MeshConversionDBO::throw_import_exception("unsupported primitive type");
    }
    if (mesh->index_count != mesh->index_data.size()) {
        MeshConversionDBO::throw_import_exception("invalid index count");
    }
    if (mesh->draw_vertex_count > mesh->vertex_count) {
        MeshConversionDBO::throw_import_exception("weird draw vertex count");
    }
    if (mesh->draw_primitive_count * 3 > mesh->index_count) {
        MeshConversionDBO::throw_import_exception("weird draw primitive count");
    }
    mesh->convert_triangles(standard_mesh.get(), material.get());
    model->update_material_list();
    if (options->recompute_missing_normals) {
        standard_mesh->recompute_vertex_normals(true);
    }
    if (options->read_back_vertices) {
        auto const count = standard_mesh->get_vertex_count();
        for (std::int32_t index = 0; index < count; ++index) {
            Vertex vertex;
            standard_mesh->get_vertex(static_cast<std::uint32_t>(index), &vertex);
        }
    }
    auto* const next = next_sibling.get();
    if (next != nullptr && next->mesh != nullptr) {
        next->convert(model, options);
    }
}
}
