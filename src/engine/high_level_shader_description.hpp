#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/shader_flag.hpp"
#include "engine/shader_program_flags.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct AttributeName;
struct JobState;
struct Renderer;
struct Shader;
struct ShaderPreprocessor;
struct ShaderSource;

inline constexpr bool INVARIANT_POSITION = NL2_INVARIANT_POSITION;

enum class HighLevelShaderLanguage : std::uint8_t {
    failed = 1,
    hlsl_3_0 = 2,
    hlsl_4_0 = 3,
    hlsl_4_1 = 4,
    glsl_1_50 = 5,
    glsl_3_30 = 6,
    glsl_4_00 = 7,
    glsl_4_50 = 8,
};

enum class HighLevelTextureType : std::uint8_t {
    two_dimensional = 1,
    multisampled = 2,
    shadow = 3,
};

enum class ShaderPlatform : std::int32_t {
    direct3d_9 = 1,
    direct3d_11 = 2,
    opengl = 3,
    vulkan = 4,
};

struct HighLevelShaderTarget {
    HighLevelShaderLanguage language{};
    std::string name;
    bool defines_value = false;
};

struct HighLevelShaderVariable {
    std::string name;
    std::int32_t component_count = 0;
    std::int32_t array_size = -1;
};

struct HighLevelShaderTexture {
    std::string name;
    HighLevelTextureType type{};
};

struct HighLevelUniform {
    std::string name;
    std::int32_t array_size = 0;
};

struct HighLevelConstantBuffer {
    std::string name;
    std::vector<HighLevelUniform> uniforms;

    void declare_uniform(char const* uniform_name, std::int32_t array_size);
    std::int32_t uniform_offset(std::string const& uniform_name) const;
};

enum class ShaderStage : std::int32_t {
    vertex = 0,
    pixel = 1,
};

struct HighLevelShaderStage {
    std::string source;
    std::string text;
    std::string code;
    std::string output_name;
    std::vector<HighLevelShaderTexture> textures;
    std::vector<HighLevelConstantBuffer> constant_buffers;
    std::vector<std::string> defines;
    std::uint16_t flags = 0;
    bool defines_hlsl_vector_types = false;
    bool requests_native_viewport_top_down = false;
    bool position_from_fragment_coordinate = false;

    void append_texture_declarations(std::string& output, HighLevelShaderLanguage language) const;
    void append_constant_buffers(std::string& output, HighLevelShaderLanguage language, ShaderStage stage) const;
    void append_header_defines(std::string& output, HighLevelShaderLanguage language) const;

private:
    static char const* language_table_entry(std::array<char const*, 6> const& table, HighLevelShaderLanguage language);
};

struct HighLevelShaderDescriptionContent {
    std::vector<HighLevelShaderTarget> targets;
    std::vector<HighLevelShaderVariable> attributes;
    std::vector<HighLevelShaderVariable> varyings;
    HighLevelShaderStage vertex;
    HighLevelShaderStage pixel;
    FilePath path;
    bool preprocess = false;

    HighLevelShaderStage& stage_at(ShaderStage stage);
    HighLevelConstantBuffer const* find_constant_buffer(std::string const& name) const;
    void declare_texture_of_type(char const* name, HighLevelTextureType type);
    void append_hlsl_vertex_signature(std::string& text, char const* position_semantic) const;
    void append_glsl_vertex_interface(std::string& text, HighLevelShaderStage const& stage, HighLevelShaderLanguage language) const;
    void append_hlsl_pixel_signature(std::string& text) const;
    void append_vertex_main(std::string& text, HighLevelShaderStage const& stage, HighLevelShaderLanguage language) const;
    void append_pixel_main(std::string& text, HighLevelShaderStage const& stage, HighLevelShaderLanguage language) const;

private:
    static char const* variable_type(std::array<char const*, 3> const& table, char const* vector_type, std::int32_t component_count);
    void append_glsl_pixel_interface(std::string& text, HighLevelShaderStage const& stage, HighLevelShaderLanguage language) const;
};

struct GeneratedShaderSources {
    std::string vertex_source;
    std::string fragment_source;
    HighLevelShaderLanguage vertex_language{};
    HighLevelShaderLanguage fragment_language{};
    std::uint32_t vertex_flags = 0;
    std::uint32_t fragment_flags = 0;
};

struct HighLevelShaderDescription : RefObject {
    HighLevelShaderDescription();
    ~HighLevelShaderDescription() override;

    std::unique_ptr<HighLevelShaderDescriptionContent> content;
    std::vector<AttributeName> attribute_names;

    void set_target(HighLevelShaderLanguage language, char const* name, bool defines_value);
    void set_stage_source(ShaderStage stage, std::string const* source);
    void declare_texture(char const* name);
    void declare_multisampled_texture(char const* name);
    void declare_shadow_texture(char const* name);
    void declare_attribute(char const* name, std::int32_t component_count);
    void declare_varying(char const* name, std::int32_t component_count, std::int32_t array_size);
    HighLevelConstantBuffer* add_constant_buffer(ShaderStage stage, char const* name);
    void set_stage_text(ShaderStage stage, std::string const* text);
    void set_vertex_code(std::string* code);
    void set_pixel_code(std::string* code, char const* output_name, bool position_from_fragment_coordinate);
    void set_preprocess(bool preprocess);
    void set_path(FilePath const& path);
    void move_stage_source(ShaderStage stage, std::string* source);
    void set_stage_source_text(ShaderStage stage, char const* source);
    void request_native_viewport_top_down(ShaderStage stage);
    void add_stage_define(ShaderStage stage, char const* define);
    void define_hlsl_vector_types(ShaderStage stage);
    void set_stage_flag_two(ShaderStage stage);
    void set_stage_flag_one(ShaderStage stage);
    void set_stage_flag_eight(ShaderStage stage);
    void copy_vertex_code(std::string const& code);
    void copy_pixel_code(std::string const& code, char const* output_name, bool position_from_fragment_coordinate);
    ShaderProgramFlags shader_flags(Renderer* renderer, bool screen_space) const;
    bool preprocess_stage(JobState& job, HighLevelShaderLanguage language, ShaderPreprocessor& preprocessor, std::string& text) const;
    GeneratedShaderSources generate_glsl_sources(JobState& job, Renderer* renderer) const;
    void declare_full_screen_vertex();
    void declare_coverage_interface(std::string const& include_text);
    std::shared_ptr<Shader> compile_shader(JobState& job, ShaderSource& source);

    static IntrusivePointer<HighLevelShaderDescription> create(std::string const& vertex_source, std::string const& pixel_source);
    static IntrusivePointer<HighLevelShaderDescription> create_stage_only(std::string const& vertex_defines, std::string const& pixel_defines);

private:
    struct LanguageSelection {
        HighLevelShaderLanguage language{};
        std::vector<std::uint64_t> targets;
        char const* version = nullptr;
    };

    static std::vector<std::uint64_t> targets_of_language(std::vector<HighLevelShaderTarget> const& targets, HighLevelShaderLanguage language);
    static LanguageSelection select_language(std::vector<HighLevelShaderTarget> const& targets, Renderer* renderer);
};

void log_source_dump(std::string const& text);

}
