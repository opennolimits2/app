#pragma once

#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/collada_document.hpp"
#include "engine/collada/document.hpp"
#include "engine/collada/material_bindings.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/model.hpp"
#include "engine/model_loader.hpp"
#include "engine/node.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine::collada {
struct TriangleAccumulator;
struct MaterialCatalog;

struct MeshCacheEntry {
    std::vector<MaterialBindings> bindings;
    IntrusivePointer<StandardMesh> mesh;
};

Source* find_source(std::unique_ptr<Source> const* begin, std::unique_ptr<Source> const* end, char const* identifier);

void decode_url_text(std::string& text);
bool resolve_image_location(std::string const& location, FilePath& result, bool name_only, ModelLoader const* loader);
void combined_transform(std::vector<std::unique_ptr<Transform>> const* transforms, Matrix4x4<double>* result);
void set_key_frames_from_matrix(Matrix4x4<double> const* matrix, engine::Node* node, double time);
void convert_instance_camera(std::unique_ptr<Camera> const* begin, std::unique_ptr<Camera> const* end, Node const* node,
                             InstanceUrl const* instance, engine::Node* target);
void convert_instance_light(std::unique_ptr<Light> const* begin, std::unique_ptr<Light> const* end, Node const* node,
                            InstanceUrl const* instance, engine::Node* target);
}
