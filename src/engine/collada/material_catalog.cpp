#include "engine/collada/material_catalog.hpp"

#include "engine/program_environment.hpp"

#include <array>
#include <utility>

namespace engine::collada {
IntrusivePointer<RefObject> MaterialCatalog::default_material_reference() {
    if (default_material.get() == nullptr) {
        {
            auto created = engine::Material::create();
            std::swap(default_material, created);
        }
        default_material->reset();
    }
    return IntrusivePointer<RefObject>::retained(default_material.get());
}
}
