#include "engine/wavefront_classes.hpp"

#include "engine/object_file_data.hpp"
#include "engine/object_group.hpp"
#include "engine/object_material_library.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/zipfile/zip_file.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {

namespace {

constexpr std::size_t MAXIMUM_POSITION_COUNT = 0x7ffffffd;

}

ObjectGroup* ObjectFileData::add_group(std::string const& name, bool is_object) {
    std::unique_ptr<ObjectGroup> group(new ObjectGroup);
    group->name = name;
    group->is_object = is_object;
    auto* const created = group.get();
    groups.push_back(std::move(group));
    return created;
}

std::int32_t ObjectFileData::material_index(std::string const& name) {
    auto const found = std::find(material_names.begin(), material_names.end(), name);
    if (found == material_names.end()) {
        material_names.push_back(name);
        return static_cast<std::int32_t>(material_names.size() - 1);
    }
    return static_cast<std::int32_t>(found - material_names.begin());
}

void ObjectFileData::add_material_library(std::unique_ptr<ObjectMaterialLibrary>& library) {
    libraries.push_back(std::move(library));
}

void ObjectFileData::add_normal(ObjectVector const& normal) {
    if (positions.size() > MAXIMUM_POSITION_COUNT) {
        return;
    }
    normals.push_back(normal);
}

void ObjectFileData::add_texture_coordinate(ObjectVector const& texture_coordinate) {
    if (positions.size() > MAXIMUM_POSITION_COUNT) {
        return;
    }
    texture_coordinates.push_back(texture_coordinate);
}

ObjectMaterial* ObjectFileData::find_material(std::string const* name) {
    for (auto const& library : libraries) {
        for (auto const& material : library->materials) {
            if (material->name == *name) {
                return material.get();
            }
        }
    }
    return nullptr;
}
}
