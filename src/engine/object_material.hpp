#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct FilePath;
struct Material;

struct ObjectMaterial {
    std::string name;
    std::array<std::string, 3> texture_names;
    float bump_scale = 1.0f;
    std::array<float, 3> diffuse;
    std::array<float, 3> specular;
    std::array<float, 3> transmission_filter;
    std::array<float, 3> ambient;
    float shininess = 100.0f;
    float transparency = 0.0f;
    float dissolve = 0.0f;
    std::int32_t illumination_model = 0;
    bool has_shininess = false;
    bool has_diffuse = false;
    bool has_specular = false;
    bool has_transmission_filter = false;
    bool has_ambient = false;
    bool has_transparency = false;
    bool has_dissolve = false;
    bool has_illumination_model = false;

    void configure(Material* material, FilePath const& directory, FilePath& texture_path) const;
};
}
