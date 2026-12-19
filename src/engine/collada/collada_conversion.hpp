#pragma once

#include "engine/collada/collada_document.hpp"
#include "engine/collada/document.hpp"
#include "engine/collada/index_layout.hpp"
#include "engine/collada/material_catalog.hpp"
#include "engine/collada/node_conversion_context.hpp"
#include "engine/collada/triangle_accumulator.hpp"
#include "engine/collada/vertex_tables.hpp"
#include "engine/model.hpp"
#include "engine/model_loader.hpp"
#include "engine/ref_object.hpp"
#include "engine/scene_model.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine::collada {

struct ConversionState {
    Model* model;
    ColladaDocument const* document;
    SceneLoadOptions const* options;
    ModelLoader loader;
    double unit_meters = 1.0;
    UpAxis up_axis = UpAxis::y_up;
    std::uint32_t fbx_exporter = 0;
    VertexTables tables;
    TriangleAccumulator accumulator;
    std::map<std::string, IntrusivePointer<RefObject>> geometries;
    MaterialCatalog catalog;
    NodeConversionContext context;
    std::map<std::string, IntrusivePointer<engine::Node>> joints;

    ConversionState(Model* target, ColladaDocument const* source, SceneLoadOptions const* load_options);
    ConversionState(ConversionState const&) = delete;
    ConversionState& operator=(ConversionState const&) = delete;

    void read_asset();
    void decode_inputs(std::vector<std::unique_ptr<Input>> const& inputs, Mesh const* mesh);
    std::int32_t add_composed_vertex(IndexLayout const& layout, std::uint32_t const* indices, std::uint64_t indices_size);
    void accumulate_triangles(Mesh const* mesh);
    void accumulate_polylists(Mesh const* mesh);
    void accumulate_polygons(Mesh const* mesh);
    void accumulate_fans(Mesh const* mesh);
    void accumulate_strips(Mesh const* mesh);
    void fill_mesh(StandardMesh* mesh);
    void convert_geometry(Geometry const& geometry, Mesh const* mesh);
    Image const* find_image_through_effect(Effect const* effect, char const* texture_name);
    void apply_texture(Effect const* effect, Shading const* shading, engine::Material* material);
    void apply_shading(Effect const* effect, Shading const* shading, engine::Material* material);
    void convert_material(collada::Material const& source);
    void convert_materials();
    void convert_scene_nodes();
    void convert_animation_time_lines();
    void bind_helper_nodes();
    void apply_unit_and_up_axis();
    void update_cameras_and_lights();
};

Model* create_conversion_model(FilePath const& directory);

}
