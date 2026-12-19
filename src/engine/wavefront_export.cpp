#include "engine/wavefront_export.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/locale_scope.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/object_corner.hpp"
#include "engine/object_face.hpp"
#include "engine/object_group.hpp"
#include "engine/object_material.hpp"
#include "engine/object_material_library.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "engine/wavefront_classes.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>

namespace engine {

namespace {

constexpr std::int32_t VERTEX_LIMIT = 0x7ffffffd;
constexpr std::int32_t DEFAULT_MATERIAL_INDEX = 0;
constexpr auto MATERIAL_LINES = {"illum 4\n", "Kd 0.5 0.5 0.5\n", "Ka 0.00 0.00 0.00\n", "Tf 1.00 1.00 1.00\n",
                                 "Ni 1.00\n", "Ks 0.00 0.00 0.00\n", "Ns 0.00\n"};

struct MaterialIndices {
    std::map<IntrusivePointer<RefObject>, std::int32_t, AddressOrder<RefObject>> indices;

    MaterialIndices() = default;
    MaterialIndices(MaterialIndices const&) = delete;
    MaterialIndices& operator=(MaterialIndices const&) = delete;
};

std::int32_t checked_count(std::size_t count) {
    return static_cast<std::int32_t>(count);
}

void verify_capacity(std::size_t count) {
    if (checked_count(count) >= VERTEX_LIMIT) {
        throw std::runtime_error("Too many vertices");
    }
}

void write_materials(ObjectFileData* data, FilePath const& path) {
    for (auto const& library : data->libraries) {
        if (library->file_name.empty()) {
            continue;
        }
        auto library_path = path.directory();
        library_path.append_component(library->file_name.c_str());
        auto const material_file = open_normal_file(library_path);
        if (material_file == nullptr || !material_file->open_for_writing()) {
            continue;
        }
        for (auto const& material : library->materials) {
            material_file->write_text("newmtl ", false);
            material_file->write_text(material->name.c_str(), false);
            material_file->write_text("\n", false);
            for (auto const* line : MATERIAL_LINES) {
                material_file->write_text(line, false);
            }
        }
        material_file->close();
    }
}

void write_group_faces(File* file, ObjectFileData* data, ObjectGroup* group, std::string& text) {
    auto const face_total = group->faces.size();
    std::int32_t last_material = -1;
    for (std::size_t face_index = 0; face_index < face_total; ++face_index) {
        ASSERT_VECTOR_INDEX(face_index, group->faces.size());
        auto const& face = group->faces[face_index];
        auto const material = face.material_index;
        if (material != last_material) {
            if (material >= 0) {
                if (data->material_names.size() > static_cast<std::size_t>(static_cast<std::uint32_t>(material))) {
                    file->write_text("usemtl ", false);
                    file->write_text(data->material_names[static_cast<std::size_t>(material)].c_str(), false);
                    file->write_text("\n", false);
                    last_material = face.material_index;
                }
            } else {
                last_material = material;
            }
        }
        file->write_text("f", false);
        for (std::uint64_t corner_index = 0; corner_index < face.corner_count; ++corner_index) {
            if (corner_index < face.inline_corners.size()) {
                face.inline_corners[corner_index].write(file, text);
            } else {
                face.extra_corners[corner_index - face.inline_corners.size()].write(file, text);
            }
        }
        file->write_text("\n", false);
    }
}

}

ObjectFileDataReference convert_model_to_object_file(JobState&, Model* model, FilePath const& name) {
    ObjectFileDataReference result;
    MaterialIndices material_indices;
    if (model == nullptr) {
        return result;
    }
    auto* const data = new ObjectFileData;
    result.reset(data);
    std::unique_ptr<ObjectMaterialLibrary> library(new ObjectMaterialLibrary);
    FilePath library_name = name;
    library_name.remove_extension();
    library_name.append(".mtl");
    library->file_name = library_name.text;
    for (auto const& material : model->materials) {
        if (material_indices.indices.find(material.get()) != material_indices.indices.end()) {
            continue;
        }
        std::string material_name = static_cast<Material*>(material.get())->name;
        library->add_material(material_name.c_str());
        auto const index = data->material_index(material_name);
        material_indices.indices.emplace(material, index);
    }
    data->add_material_library(library);
    auto const mesh_total = static_cast<std::int32_t>(model->mesh_count());
    for (std::int32_t mesh_index = 0; mesh_index < mesh_total; ++mesh_index) {
        auto* const mesh = model->mesh_at(mesh_index);
        auto* const group = data->add_group(mesh->name, true);
        auto const position_base = static_cast<std::uint32_t>(data->positions.size());
        auto const normal_base = static_cast<std::uint32_t>(data->normals.size());
        auto const texture_base = static_cast<std::uint32_t>(data->texture_coordinates.size());
        auto const vertex_total = mesh->get_vertex_count();
        for (std::int32_t vertex_index = 0; vertex_index < vertex_total; ++vertex_index) {
            Vertex vertex;
            mesh->get_vertex(static_cast<std::uint32_t>(vertex_index), &vertex);
            auto const position_count = data->positions.size();
            verify_capacity(position_count);
            if (position_count <= static_cast<std::size_t>(VERTEX_LIMIT)) {
                auto const red = static_cast<float>(vertex.color & 0xffU) / 255.0f;
                auto const green = static_cast<float>((vertex.color >> 8) & 0xffU) / 255.0f;
                auto const blue = static_cast<float>((vertex.color >> 16) & 0xffU) / 255.0f;
                auto const alpha = static_cast<float>(vertex.color >> 24) / 255.0f;
                data->positions.push_back({vertex.position.x, vertex.position.y, vertex.position.z, {red, green, blue, alpha}});
            }
            verify_capacity(data->normals.size());
            if (data->positions.size() <= static_cast<std::size_t>(VERTEX_LIMIT)) {
                data->normals.push_back({vertex.normal.x, vertex.normal.y, vertex.normal.z});
            }
            verify_capacity(data->texture_coordinates.size());
            if (data->positions.size() > static_cast<std::size_t>(VERTEX_LIMIT)) {
                continue;
            }
            data->texture_coordinates.push_back({vertex.texture_coordinates[0].x, vertex.texture_coordinates[0].y, 1.0f});
        }
        auto* const first_container = mesh->node_container();
        auto const triangle_total = first_container->face_count();
        for (std::int32_t triangle_index = 0; triangle_index < triangle_total; ++triangle_index) {
            auto* const container = mesh->node_container();
            auto* const triangle = container->face(triangle_index);
            ObjectFace face;
            face.material_index = DEFAULT_MATERIAL_INDEX;
            auto const found = material_indices.indices.find(triangle->material.get());
            if (found != material_indices.indices.end()) {
                face.material_index = found->second;
            }
            for (auto const triangle_vertex : triangle->vertices) {
                auto const offset = static_cast<std::uint32_t>(triangle_vertex);
                face.add_corner({static_cast<std::int32_t>(position_base + 1 + offset), static_cast<std::int32_t>(normal_base + 1 + offset),
                                 static_cast<std::int32_t>(texture_base + 1 + offset)});
            }
            group->faces.push_back(face);
        }
        group->sort_faces_by_material();
    }
    return result;
}

void write_object_file(ObjectFileData* data, FilePath const& path, ObjectFileExportOptions const& options) {
    ClassicLocaleScope const locale;
    System::take_last_error();
    auto const file = open_normal_file(path);
    if (file == nullptr) {
        throw std::runtime_error("Invalid path");
    }
    if (!file->open_for_writing()) {
        System::raise_last_error();
    }
    if (options.write_materials) {
        write_materials(data, path);
    }
    if (!options.comment.empty()) {
        file->write_text("# ", false);
        file->write_string(options.comment, false);
        file->write_text("\n# v.0.2\n\n", false);
    }
    std::string text;
    if (options.write_materials) {
        for (auto const& library : data->libraries) {
            if (library->file_name.empty()) {
                continue;
            }
            file->write_text("mtllib ", false);
            file->write_text(library->file_name.c_str(), false);
            file->write_text("\n", false);
        }
    }
    for (auto const& position : data->positions) {
        if (options.write_vertex_colors) {
            format_text(text, "v %g %g %g %g %g %g %g\n", static_cast<double>(position.x), static_cast<double>(position.y), static_cast<double>(position.z),
                        static_cast<double>(position.color[0]), static_cast<double>(position.color[1]), static_cast<double>(position.color[2]),
                        static_cast<double>(position.color[3]));
        } else {
            format_text(text, "v %g %g %g\n", static_cast<double>(position.x), static_cast<double>(position.y), static_cast<double>(position.z));
        }
        file->write_text(text.c_str(), false);
    }
    for (auto const& normal : data->normals) {
        format_text(text, "vn %g %g %g\n", static_cast<double>(normal.x), static_cast<double>(normal.y), static_cast<double>(normal.z));
        file->write_text(text.c_str(), false);
    }
    for (auto const& coordinate : data->texture_coordinates) {
        format_text(text, "vt %g %g\n", static_cast<double>(coordinate.x), static_cast<double>(coordinate.y));
        file->write_text(text.c_str(), false);
    }
    auto first = true;
    for (auto const& group : data->groups) {
        if (!first || !group->name.empty()) {
            file->write_text(group->is_object ? "o " : "g ", false);
            file->write_string(group->name, false);
            file->write_text("\n", false);
        }
        first = false;
        write_group_faces(file.get(), data, group.get(), text);
    }
    file->close();
}

}
