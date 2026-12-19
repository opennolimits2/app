#pragma once

#include "engine/collada/document.hpp"
#include "engine/collada_loader.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/xml.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::collada {

struct PooledString {
    ColladaLoader* loader;
    std::unique_ptr<ColladaNameNode> node;

    explicit PooledString(ColladaLoader* owner);
    PooledString(PooledString const&) = delete;
    PooledString& operator=(PooledString const&) = delete;
    ~PooledString();

    std::string& value();
};

bool interpret_geometry(ColladaLoader* loader, Geometry* geometry, XMLTagElement* tag);
bool interpret_sampler(ColladaLoader* loader, Sampler* sampler, XMLTagElement* tag);
bool interpret_vertices(ColladaLoader* loader, Vertices* vertices, XMLTagElement* tag);
bool interpret_polygons(ColladaLoader* loader, IndexListPrimitive* polygons, XMLTagElement* tag);
bool interpret_technique_common(ColladaLoader* loader, TechniqueCommon* technique, XMLTagElement* tag);
bool interpret_new_param(ColladaLoader* loader, NewParam* param, XMLTagElement* tag);
bool interpret_color_or_texture(ColladaLoader* loader, ColorOrTexture* slot, XMLTagElement* tag);
bool interpret_image(ColladaLoader* loader, Image* image, XMLTagElement* tag);
bool interpret_visual_scene(ColladaLoader* loader, VisualScene* visual_scene, XMLTagElement* tag);
bool interpret_instance_geometry(ColladaLoader* loader, InstanceGeometry* instance, XMLTagElement* tag);
bool interpret_instance_controller(ColladaLoader* loader, InstanceController* instance, XMLTagElement* tag);

}

namespace engine {

}
