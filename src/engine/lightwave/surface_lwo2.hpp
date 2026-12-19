#pragma once

#include "engine/lightwave/imap_surface_block_lwo2.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct File;
struct JobState;
}

namespace engine::lightwave {
struct Object_LWO2;
struct Surface_LWO2;
struct SurfaceConversion_LWO2;

struct Surface_LWO2 {
    std::vector<std::unique_ptr<IMAPSurfaceBlock_LWO2>> color_blocks;
    std::vector<std::unique_ptr<IMAPSurfaceBlock_LWO2>> diffuse_blocks;
    std::vector<std::unique_ptr<IMAPSurfaceBlock_LWO2>> bump_blocks;
    std::string name;
    std::string source;
    std::string vertex_color_map;
    Vector3<float> color;
    float smoothing_angle = -1;
    float diffuse = 1;
    float specular = 0;
    float glossiness = 0.4f;
    float transparency = 0;
    float reflection = 0;
    float bump = 1;
    float vertex_color_intensity = 1;
    std::int32_t reflection_image = 0;
    std::uint16_t reflection_options = 0;
    bool double_sided = false;
    bool vertex_color_has_alpha = true;

    static std::unique_ptr<Surface_LWO2> create(std::string const& name);
    void convert_surface(JobState& job, Object_LWO2 const* object, SurfaceConversion_LWO2* conversion, bool double_sided_allowed) const;
    void write_surface(File& file, Object_LWO2* object);

    Surface_LWO2() = default;
    Surface_LWO2(Surface_LWO2 const&) = delete;
    Surface_LWO2& operator=(Surface_LWO2 const&) = delete;
    ~Surface_LWO2();

    void set_source(std::string const& source_name);
    void set_vertex_color(bool has_alpha, std::string const& map_name, float intensity);
    bool has_vertex_color() const;

private:
    static std::uint8_t fraction_to_byte(float fraction);
    static IMAPSurfaceBlock_LWO2 const* first_enabled_image_block(std::vector<std::unique_ptr<IMAPSurfaceBlock_LWO2>> const& blocks);
};
}
