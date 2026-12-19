#pragma once

#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/collada_document.hpp"
#include "engine/collada/document.hpp"
#include "engine/collada/material_bindings.hpp"
#include "engine/collada/scene_conversion.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine::collada {
struct MaterialCatalog;

struct NodeConversionContext {
    NodeAnimationMap instances;
    std::vector<MeshCacheEntry> mesh_cache;

    void register_instance(Node const* source, engine::Node* node);
    void convert_instance_geometries(engine::Node* node, Node const* source, std::vector<std::unique_ptr<InstanceGeometry>> const* instances,
                                     std::map<std::string, IntrusivePointer<RefObject>> const* geometries, MaterialCatalog* catalog);
    void convert_instance_controller(std::unique_ptr<Controller> const* controllers_begin, std::unique_ptr<Controller> const* controllers_end, engine::Node* node,
                                     Node const* source, InstanceController const* instance, std::map<std::string, IntrusivePointer<RefObject>> const* geometries,
                                     MaterialCatalog* catalog, std::map<std::string, IntrusivePointer<engine::Node>>* joints);
    void convert_instance_node(ColladaDocument const* document, engine::Node* parent, InstanceUrl const* instance, Model* model,
                               std::map<std::string, IntrusivePointer<RefObject>> const* geometries, MaterialCatalog* catalog, std::map<std::string, IntrusivePointer<engine::Node>>* joints);
    void convert_node(ColladaDocument const* document, Node const* source, engine::Node* parent, Model* model,
                      std::map<std::string, IntrusivePointer<RefObject>> const* geometries, MaterialCatalog* catalog, std::map<std::string, IntrusivePointer<engine::Node>>* joints);
    void apply_transforms(Node const* source, engine::Node* node);
    IntrusivePointer<StandardMesh> build_instance_mesh(std::vector<MaterialBindings> const* bindings, char const* name, MaterialCatalog* catalog, bool skinned);
    static void attach_mesh(engine::Node* node, IntrusivePointer<StandardMesh> const& mesh);
    template <typename Item>
    static Item* find_referenced_item(std::unique_ptr<Item> const* begin, std::unique_ptr<Item> const* end, std::string const& url);

private:
    static RefObject* find_geometry(std::map<std::string, IntrusivePointer<RefObject>> const& geometries, std::string const& url);
};
}
