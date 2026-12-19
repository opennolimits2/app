#include "engine/collada/mesh_material_ids.hpp"

#include "engine/model.hpp"

#include <array>
#include <string>
#include <vector>

namespace engine::collada {
MeshMaterialIds::~MeshMaterialIds() = default;

std::vector<std::string>& MeshMaterialIds::entry_for(MeshBase* mesh) {
    return entries.try_emplace(IntrusivePointer<MeshBase>::retained(mesh)).first->second;
}

std::vector<std::string> const* MeshMaterialIds::find(MeshBase* mesh) {
    auto const position = entries.find(IntrusivePointer<MeshBase>::retained(mesh));
    if (position == entries.end()) {
        return nullptr;
    }
    return &position->second;
}
}
