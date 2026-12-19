#pragma once

#include "engine/bitmap.hpp"
#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/render_program_parser.hpp"
#include "engine/renderer_shader_setup.hpp"
#include "engine/shader_flag.hpp"
#include "engine/vector.hpp"
#include "engine/vertex_attribute_arrays.hpp"
#include "engine/vertex_elements.hpp"
#include "engine/vertex_format.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::preprocessor {
struct Impl;
}

namespace engine {

struct JobState;
struct Material;
struct MaterialTextures;
struct Renderer;
struct Shader;
struct ShaderDefineSet;
struct ShaderDefines;
struct ShaderProgram;
struct Texture;

struct RenderPass;

struct UniversalRenderProgram {
    std::vector<std::unique_ptr<RenderPass>> passes;
    VertexFormat vertex_format;
    std::int32_t max_bone_count = 0;
    ShaderFlag flags{};
    std::uint16_t enabled_stages = 0xffff;
    VertexElements vertex_elements;
    SortOrder sort_order = SortOrder::opaque;
    std::uint32_t cutout_count = 0;

    UniversalRenderProgram() = default;
    UniversalRenderProgram(UniversalRenderProgram const&) = delete;
    UniversalRenderProgram& operator=(UniversalRenderProgram const&) = delete;
    void add_pass(std::unique_ptr<RenderPass> pass);
    void add_vertex_element(std::int8_t array, VertexArrayFormat format, std::uint8_t semantic);
    void add_vertex_elements(VertexAttributeArrays& attributes, ShaderFlag const* conversion_flags);
    ~UniversalRenderProgram();
    void finish();
};

void append_shader_program_binding(std::string& text, char const* prefix, char const* vertex_program, char const* fragment_program);

bool load_text_file(JobState& job, FilePath const& path, std::string& text, bool skip_carriage_returns);
MaterialTextures const& default_material_textures();
IntrusivePointer<Bitmap> load_bitmap(JobState& job, FilePath const& path);
std::shared_ptr<Shader> create_shader(RendererShaderSetup const& setup);

}
