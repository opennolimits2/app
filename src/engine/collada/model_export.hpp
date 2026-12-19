#pragma once

#include "engine/collada/collada_document.hpp"
#include "engine/collada/collada_export.hpp"
#include "engine/collada/document.hpp"
#include "engine/collada/export_identifiers.hpp"
#include "engine/collada/file_path_text_order.hpp"
#include "engine/collada/mesh_material_ids.hpp"
#include "engine/collada/temp_export_node.hpp"
#include "engine/file_path.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/node.hpp"

#include <map>
#include <string>
#include <vector>

namespace engine::collada {
struct ModelExport {
    ColladaDocument* document;
    Model* model;
    ColladaExportAttribute attributes;
    ExportIdentifiers identifiers;
    MeshMaterialIds mesh_materials;
    std::map<FilePath, std::string, FilePathTextOrder> images;

    void export_images();
    void export_materials();
    void export_geometries();
    void export_node_animation(NodeCache& cache, engine::Node* node);
    void export_scene();
    void export_cameras();
    void export_animations();
    void convert_export_node(TempExportNode& source, collada::Node& target);

private:
    static void add_time(std::vector<double>& times, double time);
    void convert_scene_node(TempExportNode& source, collada::Node& target);
    Source& build_vector3_source(collada::Mesh& mesh, Vector3Indices const& table, bool reserve_values);
    Source& build_vector2_source(collada::Mesh& mesh, Vector2Indices const& table);
    Source& build_color_source(collada::Mesh& mesh, IdentifierIndices const& table);
};
}
