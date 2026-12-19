#pragma once

#include "engine/object_group.hpp"
#include "engine/object_material.hpp"
#include "engine/object_material_library.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct File;
struct FilePath;
struct JobState;
struct Material;
struct ModelLoader;

struct ObjectPosition {
    float x;
    float y;
    float z;
    std::array<float, 4> color;
};

struct ObjectVector {
    float x;
    float y;
    float z;
};

struct ObjectFileData {
    std::vector<std::unique_ptr<ObjectGroup>> groups;
    std::vector<std::string> material_names;
    std::vector<std::unique_ptr<ObjectMaterialLibrary>> libraries;
    std::vector<ObjectPosition> positions;
    std::vector<ObjectVector> normals;
    std::vector<ObjectVector> texture_coordinates;

    ObjectGroup* add_group(std::string const& name, bool is_object);
    std::int32_t material_index(std::string const& name);
    void add_material_library(std::unique_ptr<ObjectMaterialLibrary>& library);
    void add_normal(ObjectVector const& normal);
    void add_texture_coordinate(ObjectVector const& texture_coordinate);
    ObjectMaterial* find_material(std::string const* name);
};
}
