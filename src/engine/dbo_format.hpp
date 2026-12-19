#pragma once

#include "engine/file.hpp"
#include "engine/file_decode_exception.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model_loader.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

namespace engine {
struct DboModelOptions;
struct FilePath;
struct JobState;
struct Material;
struct Model;
struct StandardMesh;
}

namespace engine::dboformat {

enum class FrameBlock : std::uint32_t {
    end = 0,
    name = 101,
    transformation = 102,
    mesh = 103,
    first_child = 104,
    next_sibling = 105,
    position = 106,
    rotation = 107,
    scale = 108,
};

enum class MeshBlock : std::uint32_t {
    end = 0,
    fvf = 111,
    fvf_size = 112,
    vertex_count = 113,
    index_count = 114,
    vertex_data = 115,
    index_data = 116,
    primitive_type = 117,
    draw_vertex_count = 118,
    draw_primitive_count = 119,
    bone_count = 121,
    silent_skip = 122,
    default_material = 123,
    multi_material_count = 124,
    use_material = 125,
    bounds = 126,
    texture_count = 127,
    textures = 128,
    wireframe = 129,
    light = 130,
    cull = 131,
    ignored_132 = 132,
    ignored_133 = 133,
    transparency = 134,
    ghost = 135,
    ghost_mode = 136,
    ignored_137 = 137,
    sub_frames = 138,
    multi_materials = 139,
    visible = 140,
    arbitrary_value = 155,
    z_bias_flag = 156,
    z_bias_slope = 157,
    z_bias_depth = 158,
    ignored_159 = 159,
    ignored_160 = 160,
    alpha_test_value = 166,
};

enum class TextureBlock : std::uint32_t {
    name = 141,
    stage = 142,
    blend_mode = 143,
    blend_argument_first = 144,
    blend_argument_second = 145,
    address_u = 146,
    address_v = 147,
    ignored_148 = 148,
    ignored_149 = 149,
    ignored_150 = 150,
    ignored_151 = 151,
    ignored_152 = 152,
    ignored_153 = 153,
};

struct MultiMaterial {};

struct Texture {
    std::string name;
    std::uint32_t stage;
    std::uint32_t blend_mode;
    std::uint32_t blend_argument_first;
    std::uint32_t blend_argument_second;
    std::uint32_t address_u;
    std::uint32_t address_v;
};

struct Frame;

struct Mesh {
    std::uint32_t fvf = 0;
    std::uint32_t fvf_size = 0;
    std::uint32_t vertex_count = 0;
    std::uint32_t index_count = 0;
    std::uint32_t primitive_type = 0;
    std::uint32_t draw_vertex_count = 0;
    std::uint32_t draw_primitive_count = 0;
    std::uint32_t bone_count = 0;
    std::uint32_t texture_count = 0;
    std::uint32_t multi_material_count = 0;
    std::uint32_t ghost_mode = 0;
    std::uint32_t arbitrary_value = 0;
    float z_bias_slope = 0;
    float z_bias_depth = 0;
    std::uint32_t alpha_test_value = 0;
    bool z_bias_flag = false;
    bool use_material = false;
    bool default_material = false;
    bool wireframe = false;
    bool cull = false;
    bool light = false;
    bool transparency = false;
    bool visible = false;
    bool ghost = false;
    std::vector<std::unique_ptr<Frame>> sub_frames;
    std::vector<std::uint8_t> vertex_data;
    std::vector<std::uint16_t> index_data;
    std::array<float, 17> bounds;
    std::vector<MultiMaterial> multi_materials;
    std::vector<Texture> textures;

    void convert_vertices(StandardMesh* standard_mesh, DboModelOptions const* options) const;
    void convert_triangles(StandardMesh* standard_mesh, Material* material) const;
};

struct Frame {
    std::string name;
    std::array<float, 16> transformation = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    Vector3<float> position = {.x = 0, .y = 0, .z = 0};
    Vector3<float> rotation = {.x = 0, .y = 0, .z = 0};
    Vector3<float> scale = {.x = 1, .y = 1, .z = 1};
    std::unique_ptr<Frame> first_child;
    Frame* parent = nullptr;
    std::unique_ptr<Frame> next_sibling;
    std::unique_ptr<Mesh> mesh;

    void convert(Model* model, DboModelOptions const* options);
};

struct Dbo {
    std::unique_ptr<Frame> root;

    IntrusivePointer<Model> convert(JobState* job, FilePath const* directory, DboModelOptions const* options);
};

using DboReference = std::unique_ptr<Dbo>;
}
