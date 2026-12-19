#pragma once

#include "engine/collada/collada_export.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/standard_mesh.hpp"

#include <map>
#include <string>
#include <vector>

namespace engine::collada {
struct MeshMaterialIds {
    std::map<IntrusivePointer<MeshBase>, std::vector<std::string>, AddressOrder<MeshBase>> entries;

    MeshMaterialIds() = default;
    MeshMaterialIds(MeshMaterialIds const&) = delete;
    MeshMaterialIds& operator=(MeshMaterialIds const&) = delete;
    ~MeshMaterialIds();

    std::vector<std::string>& entry_for(MeshBase* mesh);
    std::vector<std::string> const* find(MeshBase* mesh);
};
}
