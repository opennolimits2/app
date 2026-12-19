#include "nolimits/editor_import_export_commands.hpp"

#include "engine/allege.hpp"
#include "engine/collada/collada_document.hpp"
#include "engine/collada/collada_export.hpp"
#include "engine/collada/model_export.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gltf_export.hpp"
#include "engine/gui/file_dialog.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/text_format.hpp"
#include "engine/wavefront_export.hpp"
#include "engine/xml.hpp"
#include "nolimits/joined_text.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_export_dialog.hpp"
#include "nolimits/terrain_vertex.hpp"
#include "nolimits/version.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr auto XML_TITLE = joined_text("Save ", application_name, " Terrain Export XML");
constexpr auto OBJ_COMMENT = joined_text(application_name, " Terrain OBJ Export");
constexpr std::size_t TUNNEL_MESH_NAME_CAPACITY = 0x100;
constexpr char const* BROWSE_TERRAIN_IDENTIFIER = "778fad05-eafa-4e49-ac9e-6d177a50fd62";

std::int64_t grid_index(Terrain const* terrain, std::int32_t column, std::int64_t row) {
    return static_cast<std::int64_t>(terrain->vertex_count_z) * static_cast<std::int64_t>(column) + row;
}

}

template <typename Format>
void Terrain::write_vertex_values(std::string& values, std::string& temporary, Format format) const {
    auto const dimension_x = vertex_count_x;
    auto const dimension_y = vertex_count_z;
    if (dimension_y < 1) {
        return;
    }
    auto const rows = static_cast<std::int64_t>(static_cast<std::uint32_t>(dimension_y));
    if (dimension_x <= 0) {
        auto remaining = static_cast<std::uint32_t>(rows);
        do {
            values.push_back('\n');
            --remaining;
        } while (remaining != 0);
        return;
    }
    for (std::int64_t row = 0; row != rows; ++row) {
        format(temporary, row);
        values.append(temporary);
        for (std::int32_t column = 1; column != dimension_x; ++column) {
            format(temporary, grid_index(this, column, row));
            values.push_back(' ');
            values.append(temporary);
        }
        values.push_back('\n');
    }
}

namespace {

void export_terrain_xml(engine::JobState& job, Park* park, Terrain* terrain) {
    auto const dimension_x = terrain->vertex_count_x;
    auto const dimension_y = terrain->vertex_count_z;
    engine::FilePath park_path = park->park_file();
    engine::FilePath default_name;
    default_name.text = park_path.file_name();
    default_name.remove_extension();
    default_name.append("_terrain.xml");
    engine::FilePath chosen_path;
    if (!choose_file(XML_TITLE.data(), ".xml", BROWSE_TERRAIN_IDENTIFIER, &default_name, "XML file (*.xml)|*.xml||", &chosen_path, nullptr)) {
        return;
    }
    engine::ClassicLocaleScope const locale;
    std::string values;
    std::string temporary;
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    auto* const root = document.create_root("root");
    auto* const terrain_tag = root->add_tag_element("terrain");
    terrain_tag->add_int32_attribute("dimX", dimension_x);
    terrain_tag->add_int32_attribute("dimY", dimension_y);
    terrain_tag->add_double_attribute("quadSize", terrain->vertex_spacing);
    auto* const heights_tag = terrain_tag->add_tag_element("heights");
    values.clear();
    auto const product = static_cast<std::int32_t>(static_cast<std::uint32_t>(dimension_y) * static_cast<std::uint32_t>(dimension_x));
    ASSERT(terrain->vertex_count == product);
    heights_tag->add_int32_attribute("count", product);
    terrain->write_vertex_values(values, temporary, [&](std::string& text, std::int64_t index) {
        auto const stored = terrain->vertices[index].height;
        engine::format_text(text, "%g", static_cast<double>(terrain_height_from_stored(stored)));
    });
    heights_tag->add_text(values);
    auto* const intensities_tag = terrain_tag->add_tag_element("intensities");
    values.clear();
    ASSERT(terrain->vertex_count == product);
    intensities_tag->add_int32_attribute("count", product);
    terrain->write_vertex_values(values, temporary, [&](std::string& text, std::int64_t index) {
        engine::format_text(text, "%X", terrain->vertices[index].layer_weights);
    });
    intensities_tag->add_text(values);
    auto* const manual_layer_flags_tag = terrain_tag->add_tag_element("manuallayerflags");
    values.clear();
    ASSERT(terrain->vertex_count == product);
    manual_layer_flags_tag->add_int32_attribute("count", product);
    terrain->write_vertex_values(values, temporary, [&](std::string& text, std::int64_t index) {
        engine::format_text(text, "%X", static_cast<std::uint32_t>(terrain->vertices[index].manual_layer_flags));
    });
    manual_layer_flags_tag->add_text(values);
    terrain->write_layers(job, root, chosen_path);
    document.format("  ");
    document.save_with_backup(job, chosen_path, nullptr);
}
}

void export_terrain(Park* park) {
    if (park == nullptr) {
        engine::log_leveled(engine::LogLevel::error, "%s\n", "Park needs to be opened");
        return;
    }
    engine::JobState job;
    engine::IntrusivePointer<TerrainExportDialog> const dialog(new TerrainExportDialog());
    if (dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr) {
        engine::log_leveled(engine::LogLevel::error, "%s\n", "Park has no terrain");
        return;
    }
    auto const format = dialog->format;
    if (format == TerrainExportFormat::xml) {
        export_terrain_xml(job, park, terrain);
        return;
    }
    auto const dimension_x = terrain->vertex_count_x;
    auto const dimension_y = terrain->vertex_count_z;
    std::vector<engine::Vertex> vertices;
    auto const vertex_total = static_cast<std::int32_t>(static_cast<std::uint32_t>(dimension_y) * static_cast<std::uint32_t>(dimension_x));
    if (vertex_total != 0) {
        vertices.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(vertex_total)));
    }
    engine::Vertex vertex;
    if (dimension_y >= 1 && dimension_x >= 1) {
        for (std::int32_t row = 0; row != dimension_y; ++row) {
            for (std::int32_t column = 0; column != dimension_x; ++column) {
                terrain->terrain_vertex(column, row, vertex, false);
                vertex.texture_coordinates = {};
                vertex.color = 0;
                vertices.push_back(vertex);
            }
        }
    }
    auto model = engine::create_model();
    auto material = engine::Material::create();
    material->reset();
    material->set_name_text("mat");
    auto mesh = engine::create_standard_mesh();
    mesh->set_name_text("terrain");
    mesh->resize_vertices(static_cast<std::int32_t>(vertices.size()), false);
    mesh->clear_vertices();
    {
        std::uint32_t index = 0;
        for (auto const& entry : vertices) {
            mesh->set_vertex(index, entry);
            ++index;
        }
    }
    auto const last_column = dimension_x - 1;
    auto const last_row = dimension_y - 1;
    std::vector<engine::StandardFace> faces;
    faces.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(
        static_cast<std::uint32_t>(last_column) * static_cast<std::uint32_t>(last_row) * 2U))));
    {
        engine::StandardFace face_holder;
        face_holder.material = engine::IntrusivePointer<engine::RefObject>::retained(material.get());
        std::vector<TerrainTile*> carved_tiles;
        if (dimension_y >= 2 && dimension_x >= 2) {
            for (std::int32_t row = 0; row != last_row; ++row) {
                auto const row_base = row * dimension_x;
                auto const next_row_base = (row + 1) * dimension_x;
                for (std::int32_t column = 0; column != last_column; ++column) {
                    auto const pair = terrain->vertex_pair(column, row);
                    auto* const tile = terrain->tiles[pair.tile].get();
                    if (tile->is_intersect_mode()) {
                        if (std::find(carved_tiles.begin(), carved_tiles.end(), tile) == carved_tiles.end()) {
                            carved_tiles.push_back(tile);
                        }
                        continue;
                    }
                    auto const first = column + row_base;
                    auto const second = column + 1 + row_base;
                    auto const third = column + 1 + next_row_base;
                    face_holder.vertices = {first, second, third};
                    faces.push_back(face_holder);
                    auto const fourth = column + next_row_base;
                    face_holder.vertices = {third, fourth, first};
                    faces.push_back(face_holder);
                }
            }
        }
        std::int32_t tunnel_index = 0;
        for (auto* const tile : carved_tiles) {
            auto const tunnel_vertex_count = tile->mesh_vertex_count;
            auto const tunnel_face_count = static_cast<std::int32_t>(tile->carved_triangle_count());
            if (tunnel_face_count < 1) {
                continue;
            }
            engine::StandardFace tunnel_face_holder;
            tunnel_face_holder.material = engine::IntrusivePointer<engine::RefObject>::retained(material.get());
            auto tunnel_mesh = engine::create_standard_mesh();
            std::array<char, TUNNEL_MESH_NAME_CAPACITY> tunnel_name;
            std::snprintf(tunnel_name.data(), tunnel_name.size(), "tunneltile%d", tunnel_index);
            tunnel_mesh->set_name_text(tunnel_name.data());
            tunnel_mesh->resize_vertices(tunnel_vertex_count, false);
            tunnel_mesh->clear_vertices();
            engine::Vertex tunnel_vertex;
            for (std::int32_t index = 0; index != tunnel_vertex_count; ++index) {
                tile->carved_vertex(index, tunnel_vertex);
                tunnel_vertex.texture_coordinates = {};
                tunnel_vertex.color = 0;
                tunnel_mesh->set_vertex(static_cast<std::uint32_t>(index), tunnel_vertex);
            }
            tunnel_mesh->resize_node_entries(tunnel_face_count, false);
            ++tunnel_index;
            for (std::int32_t index = 0; index != tunnel_face_count; ++index) {
                tile->carved_triangle(index, tunnel_face_holder.vertices);
                auto const& corners = tunnel_face_holder.vertices;
                ASSERT(corners[0] < tunnel_vertex_count && corners[1] < tunnel_vertex_count && corners[2] < tunnel_vertex_count);
                tunnel_mesh->set_node_entry(index, tunnel_face_holder);
            }
            tunnel_mesh->remove_unreferenced_vertices();
            model->add_mesh(tunnel_mesh.get());
            model->create_mesh_node(tunnel_mesh.get());
        }
    }
    mesh->resize_node_entries(static_cast<std::int32_t>(faces.size()), false);
    {
        std::int32_t index = 0;
        for (auto const& face : faces) {
            mesh->set_node_entry(index, face);
            ++index;
        }
    }
    mesh->remove_unreferenced_vertices();
    model->add_mesh(mesh.get());
    model->create_mesh_node(mesh.get());
    model->update_material_list();
    engine::FilePath chosen_path;
    if (format == TerrainExportFormat::collada) {
        {
            engine::FilePath default_name("terrain.dae");
            if (!choose_file("Save DAE file", ".dae", BROWSE_TERRAIN_IDENTIFIER, &default_name, "Collada DAE file (*.dae)|*.dae||", &chosen_path, nullptr)) {
                return;
            }
        }
        WaitCursorScope const wait_cursor(engine::gui::is_initialized());
        engine::ColladaDocumentReference const document(new engine::ColladaDocument());
        engine::collada::ModelExport state{.document = document.get(), .model = model.get(), .attributes = engine::ColladaExportAttribute{}};
        document->export_asset();
        state.export_images();
        state.export_materials();
        state.export_geometries();
        state.export_cameras();
        state.export_animations();
        state.export_scene();
        auto const file = engine::open_normal_file(chosen_path);
        if (file == nullptr) {
            return;
        }
        try {
            document.get()->write(file.get());
        } catch (std::exception const& exception) {
            engine::log_leveled(engine::LogLevel::error, "%s\n", exception.what());
        }
        return;
    }
    if (format == TerrainExportFormat::gltf) {
        {
            engine::FilePath default_name("terrain.gltf");
            if (!choose_file("Save glTF file", ".gltf", BROWSE_TERRAIN_IDENTIFIER, &default_name, "glTF file (*.gltf)|*.gltf||", &chosen_path, nullptr)) {
                return;
            }
        }
        engine::FilePath buffer_path = chosen_path;
        buffer_path.remove_extension();
        buffer_path.append(".bin");
        if (!engine::gui::FileDialog::confirm_overwrite(&buffer_path, nullptr)) {
            return;
        }
        WaitCursorScope const wait_cursor(engine::gui::is_initialized());
        auto asset = engine::convert_model_to_gltf(job, model.get(), engine::GltfExportAttribute{});
        if (asset != nullptr) {
            try {
                asset->save(job, chosen_path, false);
            } catch (std::exception const& exception) {
                engine::log_leveled(engine::LogLevel::error, "%s\n", exception.what());
            }
        }
        return;
    }
    if (format == TerrainExportFormat::obj) {
        {
            engine::FilePath default_name("terrain.obj");
            if (!choose_file("Save OBJ file", ".obj", BROWSE_TERRAIN_IDENTIFIER, &default_name, "Wavefront OBJ (*.obj)|*.obj||", &chosen_path, nullptr)) {
                return;
            }
        }
        WaitCursorScope const wait_cursor(engine::gui::is_initialized());
        engine::FilePath object_name = chosen_path;
        object_name.remove_extension();
        object_name.reduce_to_file_name();
        auto object_data = engine::convert_model_to_object_file(job, model.get(), object_name);
        if (object_data != nullptr) {
            engine::ObjectFileExportOptions options;
            options.comment = OBJ_COMMENT.data();
            options.write_materials = false;
            options.write_vertex_colors = false;
            engine::write_object_file(object_data.get(), chosen_path, options);
        }
    }
}
}
