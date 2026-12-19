#pragma once

#include "engine/lowlevelshader/instruction.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::lowlevelshader {

enum class ProgramType : std::uint8_t {
    vertex = 1,
    fragment = 2,
};

enum class ProgramAttributeBinding : std::uint8_t {
    none = 0,
    vertex_position = 1,
    vertex_primary_color = 2,
    vertex_secondary_color = 3,
    vertex_normal = 4,
    vertex_texture_coordinate = 5,
    vertex_attribute = 6,
    fragment_primary_color = 7,
    fragment_secondary_color = 8,
    fragment_texture_coordinate = 9,
    fragment_position = 10,
};

struct ProgramAttribute {
    std::string name;
    ProgramAttributeBinding binding = ProgramAttributeBinding::none;
    std::int32_t index = -1;
    bool no_perspective = false;
    bool centroid = false;
    bool used = false;
};

struct ProgramConstant {
    std::string name;
    std::array<float, 4> values{};
};

enum class ProgramParameterBinding : std::int32_t {
    none = 0,
    program_env = 1,
    matrix_projection = 2,
    matrix_view_projection = 3,
    matrix_previous_frame_view_projection = 4,
    matrix_view = 5,
    matrix_model_view_projection = 6,
    matrix_model_view = 7,
    matrix_model_view_row = 8,
    matrix_model_view_inverse = 9,
    matrix_inverse_transpose = 10,
    matrix_model_view_inverse_transpose_row = 11,
    eye_to_world3 = 12,
    light_position = 13,
    light_diffuse = 14,
    light_ambient = 15,
    material_color = 16,
    material_workflow = 17,
    clip_plane = 18,
    ndc_to_window_coordinate_conversion = 19,
    shadow_matrices = 20,
    shadow_current_light_matrix = 21,
    shadow_consts = 22,
    shadow_hq_offsets = 23,
    shadow_current_light_hq_offsets = 24,
    ambient_mask = 25,
    view_world_position = 26,
    queue_lod_fade = 27,
    user_vector = 28,
};

struct ProgramParameter {
    std::string name;
    std::int32_t count = 0;
    std::int32_t index = -1;
    ProgramParameterBinding binding = ProgramParameterBinding::none;
    bool array_parameter = false;
    bool used = false;

    ProgramParameter() {}
};

enum class ProgramOutputBinding : std::uint8_t {
    none = 0,
    position = 1,
    texture_coordinate = 2,
    color = 3,
    depth = 4,
};

struct ProgramOutput {
    std::string name;
    ProgramOutputBinding binding = ProgramOutputBinding::none;
    std::int32_t index = -1;
    std::array<std::uint8_t, 4> written_components = {};
    bool no_perspective = false;
    bool centroid = false;
};

struct ProgramSampler {
    std::string name;
    std::int32_t unit = 0;
    std::uint8_t type = 0;
    bool level_zero = false;
};

struct LowLevelShaderProgram {
    ProgramType type{};
    std::uint16_t options = 0;
    std::string source_path;
    std::vector<ProgramAttribute> attributes;
    std::vector<ProgramConstant> constants;
    std::vector<ProgramParameter> parameters;
    std::vector<ProgramOutput> outputs;
    std::vector<std::string> temporaries;
    std::vector<std::string> address_registers;
    std::vector<ProgramSampler> samplers;
    std::vector<Instruction> instructions;

    void clear();
    std::size_t find_output(char const* name) const;
    void add_comment(char const* first, char const* second);
};

}
