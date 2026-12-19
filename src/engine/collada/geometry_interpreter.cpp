#include "engine/collada/interpreter.hpp"

#include <memory>

namespace engine::collada {
bool interpret_geometry(ColladaLoader* loader, Geometry* geometry, XMLTagElement* tag) {
    tag->get_attribute("id", geometry->id);
    tag->get_attribute("name", geometry->name);
    if (auto* asset_tag = tag->find_tag_element("asset")) {
        if (geometry->asset == nullptr) {
            geometry->asset = std::make_unique<Asset>();
        }
        if (!loader->interpret_asset(geometry->asset.get(), asset_tag)) {
            return false;
        }
    }
    auto* mesh_tag = tag->find_tag_element("mesh");
    if (mesh_tag != nullptr && geometry->mesh == nullptr) {
        geometry->mesh = std::make_unique<Mesh>();
        loader->interpret_mesh(geometry->mesh.get(), mesh_tag);
    }
    return true;
}

}
