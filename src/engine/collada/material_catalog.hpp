#pragma once

#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/document.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <string>

namespace engine::collada {
struct MaterialCatalog {
    IntrusivePointer<engine::Material> default_material;
    std::map<std::string, IntrusivePointer<RefObject>> materials;

    IntrusivePointer<RefObject> default_material_reference();
};
}
