#pragma once

#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/document.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <string>

namespace engine::collada {
struct MaterialCatalog;

struct MaterialBindings {
    std::map<std::string, std::string> targets;
    IntrusivePointer<RefObject> geometry;
    Controller const* controller = nullptr;

    MaterialBindings(RefObject* source, BindMaterial const* bind_material, Controller const* skin_controller);

    IntrusivePointer<RefObject> resolve_material(RefObject* material, MaterialCatalog* catalog) const;
};
}
