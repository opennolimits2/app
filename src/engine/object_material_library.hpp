#pragma once

#include "engine/object_material.hpp"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct File;
struct JobState;
struct ModelLoader;

struct ObjectMaterialLibrary {
    std::string file_name;
    std::vector<std::unique_ptr<ObjectMaterial>> materials;

    ObjectMaterial* add_material(char const* name);
    static std::unique_ptr<ObjectMaterialLibrary> parse(ModelLoader* loader, JobState* job, File* file);

private:
    static bool read_three_floats(std::string& line, std::string& token, std::array<float, 3>& values);
    static void skip_tokens(std::string& line, std::string& token, int count);
    static bool consume_bump_option(std::string& line, std::string& token, ObjectMaterial* material);
};
}
