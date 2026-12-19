#include "engine/collada/material_bindings.hpp"

#include "engine/collada/material_catalog.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/program_environment.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <string>

namespace engine::collada {
IntrusivePointer<RefObject> MaterialBindings::resolve_material(RefObject* material, MaterialCatalog* catalog) const {
    auto const& material_name = static_cast<engine::Material*>(material)->name;
    auto found = targets.begin();
    if (!material_name.empty() || targets.size() != 1) {
        found = targets.find(material_name);
        if (found == targets.end()) {
            return catalog->default_material_reference();
        }
    }
    auto const& target = found->second;
    if (target.empty() || target[0] != '#') {
        return catalog->default_material_reference();
    }
    auto const registered = catalog->materials.find(std::string(target.c_str() + 1));
    if (registered == catalog->materials.end()) {
        return catalog->default_material_reference();
    }
    return registered->second;
}

MaterialBindings::MaterialBindings(RefObject* source, BindMaterial const* bind_material, Controller const* skin_controller)
    : geometry(IntrusivePointer<RefObject>::retained(source)), controller(skin_controller) {
    if (bind_material == nullptr) {
        return;
    }
    for (auto const& instance : bind_material->instance_materials) {
        if (instance->symbol.empty() || instance->target.empty()) {
            continue;
        }
        targets.emplace(instance->symbol, instance->target);
    }
}
}
