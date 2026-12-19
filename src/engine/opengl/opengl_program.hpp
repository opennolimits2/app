#pragma once

#include "engine/environment_state.hpp"
#include "engine/flags.hpp"
#include "engine/glsl/program_group_item.hpp"
#include "engine/glsl/program_parameter.hpp"
#include "engine/glsl/shader_reflection.hpp"
#include "engine/glsl/shader_type.hpp"
#include "engine/matrix_state.hpp"
#include "engine/numbered_source.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_flag.hpp"
#include "engine/shared_resource.hpp"
#include "engine/shared_resource_key.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

namespace lowlevelshader {
enum class ProgramParameterBinding : std::int32_t;
}

struct EnvironmentState;
struct EnvironmentUniforms;
struct FilePath;
struct JobState;
struct RenderPass;
struct RenderProgram;
struct Renderer;
struct ShaderDefines;
struct SharedResource;
struct SharedResourceKey;
struct Texture;

}

namespace engine::opengl {

struct ProgramUniformGroup {
    std::string name;
    std::vector<glsl::ProgramGroupItem> items;
    std::int32_t total_vector_count = 0;
    std::string block_name;
    glsl::ShaderType shader_type = glsl::ShaderType::vertex;
    GLint linked_location = -1;
    std::int32_t linked_vector_count = 0;
};

struct ProgramUniformBlock {
    std::uint32_t state = 0;
    GLint location = -1;
    std::uint32_t parameter_index = 0;
    EnvironmentParameters parameters;
};

struct GL3Shader : SharedResource {
    explicit GL3Shader(GLuint name);
    ~GL3Shader() override;

    GLuint shader_name = 0;
    glsl::ShaderReflection reflection;

    glsl::ShaderReflection& reflection_data();
};

struct ProgramLocation {
    std::int32_t uniform_array_index = -1;
    GLint group_location = -1;
    GLint element_location = -1;
};

struct GL3Program : SharedResource {
    GL3Program(GLuint name, std::shared_ptr<GL3Shader> const* vertex, std::shared_ptr<GL3Shader> const* fragment);
    ~GL3Program() override;

    GLuint program_name = 0;
    std::vector<ProgramUniformGroup> uniform_groups;
    std::vector<ProgramUniformBlock> uniform_blocks;
    std::vector<glsl::ProgramParameter> parameters;
    std::shared_ptr<GL3Shader> vertex_shader;
    std::shared_ptr<GL3Shader> fragment_shader;

    bool find_queue_location(ProgramLocation* location, std::int32_t parameter, glsl::ShaderType type) const;
};

struct EnvironmentStateLists {
    std::vector<EnvironmentState> vertex;
    std::vector<EnvironmentState> fragment;
};

std::shared_ptr<GL3Shader> make_gl3_shader(GLuint name);
std::shared_ptr<GL3Program> make_gl3_program(GLuint name, std::shared_ptr<GL3Shader> const* vertex, std::shared_ptr<GL3Shader> const* fragment);
GLuint compile_shader(JobState& job, std::string const& source, GLenum type, bool report_warnings);
void report_shader_log(JobState& job, GLuint shader, GLenum type, bool warning);
bool link_program(JobState& job, GLuint program);

void release_program_binding();
void write_environment_parameters(EnvironmentUniforms& uniforms, GL3Program const* program, bool object_states, EnvironmentStateLists const* lists);

}
