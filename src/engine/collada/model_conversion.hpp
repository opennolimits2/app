#pragma once

#include "engine/collada/collada_document.hpp"
#include "engine/collada/collada_export.hpp"
#include "engine/collada/document.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/node.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_mesh.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace engine {

struct Model;
struct NodeCache;

}

namespace engine::collada {

constexpr auto MESH_PREFIX = "Mesh";
constexpr auto MATERIAL_PREFIX = "Material";
constexpr auto FLOAT_TYPE = "float";

}
