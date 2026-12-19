#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/ref_object.hpp"
#include "engine/shared_resource.hpp"
#include "engine/vector.hpp"
#include "nolimits/creation_mesh.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct NLSceneObject;

struct CachedModelParameters {
    std::int32_t options;
    engine::Vector3<float> scale;
};

std::unique_ptr<TemplatePolygons> build_template_polygons(std::vector<engine::StandardFace>* triangles);
void build_template_geometry(TemplatePolygons* polygons, engine::MeshBase* mesh, std::vector<engine::Vertex>* vertices,
                             std::vector<engine::StandardFace>* faces, std::vector<engine::IntrusivePointer<engine::Material>>* materials,
                             TextureMappingOptions const& options);

}
