#include "engine/glsl/glsl_low_level_shader_program_code_generator.hpp"

#include "engine/allege.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/locale_scope.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/lowlevelshader/low_level_shader_program_code_generator.hpp"
#include "engine/lowlevelshader/write_mask.hpp"
#include "engine/glsl/glsl_code_generator.hpp"
#include "engine/glsl/shader_reflection.hpp"
#include "engine/text_format.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>

namespace engine::glsl {
using lowlevelshader::contains_name;
using lowlevelshader::Instruction;
using lowlevelshader::LowLevelShaderProgram;
using lowlevelshader::Opcode;
using lowlevelshader::ProgramAttribute;
using lowlevelshader::ProgramAttributeBinding;
using lowlevelshader::ProgramOutput;
using lowlevelshader::ProgramOutputBinding;
using lowlevelshader::ProgramParameterBinding;
using lowlevelshader::ProgramType;
using lowlevelshader::Register;
using lowlevelshader::RegisterType;
using lowlevelshader::WriteMask;

namespace {

struct StateParameter {
    ProgramParameterBinding binding = ProgramParameterBinding::none;
    char const* name = nullptr;
};

constexpr std::array STATE_PARAMETERS = {
    StateParameter{.binding = ProgramParameterBinding::matrix_projection, .name = "uStateProj"},
    StateParameter{.binding = ProgramParameterBinding::matrix_view_projection, .name = "uStateViewProj"},
    StateParameter{.binding = ProgramParameterBinding::matrix_previous_frame_view_projection, .name = "uStatePrevFrameViewProj"},
    StateParameter{.binding = ProgramParameterBinding::matrix_view, .name = "uStateView"},
    StateParameter{.binding = ProgramParameterBinding::eye_to_world3, .name = "uStateEyeToWorld3"},
    StateParameter{.binding = ProgramParameterBinding::light_position, .name = "uStateLightPosition"},
    StateParameter{.binding = ProgramParameterBinding::clip_plane, .name = "uStateClipPlane"},
    StateParameter{.binding = ProgramParameterBinding::ndc_to_window_coordinate_conversion, .name = "uStateNDCToWincoord"},
    StateParameter{.binding = ProgramParameterBinding::shadow_matrices, .name = "uStateShadowMatrices"},
    StateParameter{.binding = ProgramParameterBinding::shadow_consts, .name = "uStateShadowConsts"},
    StateParameter{.binding = ProgramParameterBinding::shadow_hq_offsets, .name = "uStateShadowHQOffsets"},
    StateParameter{.binding = ProgramParameterBinding::view_world_position, .name = "uStateViewWorldPos"},
    StateParameter{.binding = ProgramParameterBinding::user_vector, .name = "uStateUserGlobal"},
};

constexpr std::array SINGLE_VECTOR_BINDINGS = {ProgramParameterBinding::matrix_model_view_row,
                                               ProgramParameterBinding::matrix_model_view_inverse_transpose_row,
                                               ProgramParameterBinding::light_diffuse,
                                               ProgramParameterBinding::light_ambient,
                                               ProgramParameterBinding::material_color,
                                               ProgramParameterBinding::material_workflow,
                                               ProgramParameterBinding::ambient_mask,
                                               ProgramParameterBinding::queue_lod_fade};
constexpr std::array MATRIX_BINDINGS = {ProgramParameterBinding::matrix_model_view_projection,
                                        ProgramParameterBinding::matrix_model_view,
                                        ProgramParameterBinding::matrix_model_view_inverse,
                                        ProgramParameterBinding::matrix_inverse_transpose,
                                        ProgramParameterBinding::shadow_current_light_matrix,
                                        ProgramParameterBinding::shadow_current_light_hq_offsets};

constexpr std::uint32_t FOUR_HUNDRED_VERSION_MINIMUM = 0x400;
constexpr std::uint32_t THREE_THIRTY_VERSION_MINIMUM = 0x303;
constexpr std::uint16_t invariant_position_options = 0xb;
constexpr std::uint16_t dump_source_option = 0x4;
constexpr std::size_t state_block_binding = 0;
constexpr std::size_t SOURCE_RESERVE_SIZE = 0xbb8;

constexpr auto STATE_BLOCK_MEMBERS = {
    "  vec4 uStateLightPosition;\n",   "  vec4 uStateProj[4];\n",
    "  vec4 uStateViewProj[4];\n",     "  vec4 uStateView[4];\n",
    "  vec4 uStatePrevFrameViewProj[4];\n", "  vec4 uStateEyeToWorld3[3];\n",
    "  vec4 uStateClipPlane;\n",       "  vec4 uStateNDCToWincoord;\n",
    "  vec4 uStateViewWorldPos;\n",    "  vec4 uStateShadowMatrices[12];\n",
    "  vec4 uStateShadowConsts[3];\n", "  vec4 uStateShadowHQOffsets[4];\n",
    "  vec4 uStateUserGlobal[32];\n",
};

template <typename Value>
std::string formatted(char const* format, Value value) {
    std::array<char, 0x100> buffer{};
    std::snprintf(buffer.data(), buffer.size(), format, value);
    return buffer.data();
}

bool is_listed(ProgramParameterBinding binding, auto const& bindings) {
    return std::find(bindings.begin(), bindings.end(), binding) != bindings.end();
}

class Generation {
public:
    Generation(GLSLLowLevelShaderProgramCodeGenerator& generator, GLSLGeneratorOptions const& options, LowLevelShaderProgram const& program,
               std::string& source, ShaderReflection& reflection)
        : generator(generator), options(options), program(program), source(source), reflection(reflection) {}

    bool run() {
        reset();
        write_version();
        source.append("// Automatically generated by LowLevelShaderProgram to GLSL shader converter\n");
        if (is_vertex() || is_fragment()) {
            source.append(is_vertex() ? "// Vertex shader\n" : "// Fragment shader\n");
        }
        if (!write_attributes() || !write_outputs()) {
            return false;
        }
        write_state_parameters();
        if (!write_group_parameters()) {
            return false;
        }
        write_samplers();
        write_constants();
        write_environment_bases_interface();
        source.append("void main()\n{\n");
        write_environment_range_copy();
        write_registers();
        write_instructions();
        write_vulkan_epilog();
        source.append("}\n");
        if ((program.options & dump_source_option) != 0) {
            log_source_dump(source);
        }
        return !generator.has_error;
    }

private:
    GLSLLowLevelShaderProgramCodeGenerator& generator;
    GLSLGeneratorOptions const& options;
    LowLevelShaderProgram const& program;
    std::string& source;
    ShaderReflection& reflection;
    bool fused = false;
    bool layout_locations = false;
    std::optional<ShaderUniformGroup> ranged_group;

    bool is_vertex() const {
        return program.type == ProgramType::vertex;
    }

    bool is_fragment() const {
        return program.type == ProgramType::fragment;
    }

    bool explicit_layouts() const {
        return options.explicit_layouts || options.vulkan;
    }

    bool uniform_blocks() const {
        return options.uniform_blocks || options.vulkan;
    }

    void reset() {
        generator.clear_error();
        generator.variables.clear();
        generator.declared_names.clear();
        reflection.clear();
        source.clear();
        source.reserve(SOURCE_RESERVE_SIZE);
    }

    void write_version() {
        auto core_profile = false;
        if (options.vulkan) {
            fused = true;
            source.append("#version 450\n");
        } else if (explicit_layouts()) {
            fused = true;
            source.append("#version 450\n");
            source.append("#extension GL_ARB_separate_shader_objects : enable\n");
        } else {
            auto texel_fetch = false;
            auto multiply_add = false;
            for (auto const& instruction : program.instructions) {
                auto const opcode = instruction.opcode;
                if (opcode == Opcode::texel_fetch_multisample || opcode == Opcode::texel_fetch) {
                    texel_fetch = true;
                } else if (opcode == Opcode::multiply_add) {
                    multiply_add = true;
                }
            }
            if (texel_fetch || (multiply_add && options.gl_version >= FOUR_HUNDRED_VERSION_MINIMUM)) {
                source.append("#version 400 core\n");
                core_profile = true;
                fused = true;
            } else if (options.gl_version >= THREE_THIRTY_VERSION_MINIMUM) {
                source.append("#version 330 core\n");
                core_profile = true;
            } else {
                source.append("#version 150 core\n");
                source.append("#ifdef GL_ARB_explicit_attrib_location\n");
                source.append("#extension GL_ARB_explicit_attrib_location : enable\n");
                source.append("#endif\n");
            }
        }
        layout_locations = core_profile || explicit_layouts();
    }

    void add_variable(std::string const& key, std::string name, std::int32_t component_count, std::int32_t element_count,
                      bool level_zero, std::int32_t base_offset, VariableType type) {
        generator.variables.try_emplace(key, GLSLVariable{.name = std::move(name),
                                                          .component_count = component_count,
                                                          .element_count = element_count,
                                                          .level_zero = level_zero,
                                                          .base_offset = base_offset,
                                                          .type = type});
    }

    void add_plain_variable(std::string const& key, std::string name) {
        add_variable(key, std::move(name), 4, 1, false, -1, VariableType::vector);
    }

    bool is_declared(char const* name) const {
        return contains_name(&generator.declared_names, &name);
    }

    void declare_name(std::string const& name) {
        generator.declared_names.push_back(name);
    }

    void write_input_flags(bool no_perspective, bool centroid) {
        if (no_perspective) {
            source.append("noperspective ");
        }
        if (centroid) {
            source.append("centroid ");
        }
    }

    bool write_attributes() {
        for (auto const& attribute : program.attributes) {
            switch (attribute.binding) {
            case ProgramAttributeBinding::vertex_attribute:
                if (!write_vertex_attribute(attribute)) {
                    return false;
                }
                break;
            case ProgramAttributeBinding::fragment_primary_color:
                write_color_input(attribute, "vfCol0", "layout(location = 0) ", "in vec4 vfCol0;\n");
                break;
            case ProgramAttributeBinding::fragment_secondary_color:
                write_color_input(attribute, "vfCol1", "layout(location = 1) ", "in vec4 vfCol1;\n");
                break;
            case ProgramAttributeBinding::fragment_texture_coordinate:
                if (!write_texture_coordinate_input(attribute)) {
                    return false;
                }
                break;
            case ProgramAttributeBinding::fragment_position:
                add_plain_variable(attribute.name, "gl_FragCoord");
                break;
            default:
                generator.report_error_message("Unknown or unimplemented attribute");
                return false;
            }
        }
        return true;
    }

    bool write_vertex_attribute(ProgramAttribute const& attribute) {
        if (attribute.index == -1) {
            generator.report_error_message("Vertex attribute with invalid index");
            return false;
        }
        auto const name = formatted("vAttrib%u", static_cast<std::uint32_t>(attribute.index));
        if (!is_declared(name.c_str())) {
            auto const layout = formatted("layout(location = %d) ", attribute.index);
            if (layout_locations) {
                source.append(layout);
            } else {
                source.append("#ifdef GL_ARB_explicit_attrib_location\n");
                source.append(layout);
                source.append("\n#endif\n");
            }
            source.append("in vec4 ");
            source.append(name);
            source.append(";\n");
            declare_name(name);
            reflection.bindings.push_back({.name = name, .value = attribute.index, .type = ShaderBindingType::attribute});
        }
        add_plain_variable(attribute.name, name);
        return true;
    }

    void write_color_input(ProgramAttribute const& attribute, char const* name, char const* layout, char const* declaration) {
        if (!is_declared(name)) {
            if (explicit_layouts()) {
                source.append(layout);
            }
            write_input_flags(attribute.no_perspective, attribute.centroid);
            source.append(declaration);
            declare_name(name);
        }
        add_plain_variable(attribute.name, name);
    }

    bool write_texture_coordinate_input(ProgramAttribute const& attribute) {
        if (attribute.index == -1) {
            generator.report_error_message("Texcoord attribute with invalid index");
            return false;
        }
        auto const name = formatted("vfTC%u", static_cast<std::uint32_t>(attribute.index));
        if (!is_declared(name.c_str())) {
            if (explicit_layouts()) {
                source.append(formatted("layout(location = %d) ", attribute.index + 2));
            }
            write_input_flags(attribute.no_perspective, attribute.centroid);
            source.append("in vec4 ");
            source.append(name);
            source.append(";\n");
            declare_name(name);
        }
        add_plain_variable(attribute.name, name);
        return true;
    }

    std::int32_t color_register_count() {
        std::int32_t count = 1;
        if (!is_fragment()) {
            return count;
        }
        for (auto const& output : program.outputs) {
            if (output.binding == ProgramOutputBinding::color && output.index >= count) {
                count = output.index + 1;
            }
        }
        if (count > static_cast<std::int32_t>(options.max_color_attachments)) {
            generator.report_error("Too many color output registers: %d (Max supported: %d)", count,
                                                  static_cast<std::int32_t>(options.max_color_attachments));
        }
        return count;
    }

    bool write_outputs() {
        auto const color_registers = color_register_count();
        for (auto const& output : program.outputs) {
            switch (output.binding) {
            case ProgramOutputBinding::position:
                add_plain_variable(output.name, "gl_Position");
                if (INVARIANT_POSITION &&(program.options & invariant_position_options) != 0) {
                    source.append("invariant gl_Position;\n");
                }
                break;
            case ProgramOutputBinding::texture_coordinate:
                if (!write_texture_coordinate_output(output)) {
                    return false;
                }
                break;
            case ProgramOutputBinding::color:
                write_color_output(output, color_registers);
                break;
            case ProgramOutputBinding::depth:
                add_variable(output.name, "gl_FragDepth", 1, 1, false, -1, VariableType::vector);
                break;
            default:
                generator.report_error("Internal error: unknown output: %d", static_cast<std::int32_t>(output.binding));
                return false;
            }
        }
        return true;
    }

    bool write_texture_coordinate_output(ProgramOutput const& output) {
        if (output.index == -1) {
            generator.report_error_message("Texcoord attribute with invalid index");
            return false;
        }
        auto const name = formatted("vfTC%u", static_cast<std::uint32_t>(output.index));
        if (!is_declared(name.c_str())) {
            if (explicit_layouts()) {
                source.append(formatted("layout(location = %d) ", output.index + 2));
            }
            if (output.no_perspective) {
                source.append("noperspective ");
            }
            if (output.centroid) {
                source.append("centroid ");
            }
            source.append("out vec4 ");
            source.append(name);
            source.append(";\n");
            declare_name(name);
        }
        add_plain_variable(output.name, name);
        return true;
    }

    void write_vertex_color_output(ProgramOutput const& output, char const* name, char const* declaration) {
        if (!is_declared(name)) {
            if (explicit_layouts()) {
                source.append(formatted("layout(location = %d) ", output.index));
            }
            source.append(declaration);
            declare_name(name);
        }
        add_plain_variable(output.name, name);
    }

    void write_color_output(ProgramOutput const& output, std::int32_t color_registers) {
        if (is_vertex()) {
            if (output.index == 1) {
                write_vertex_color_output(output, "vfCol1", "out vec4 vfCol1;\n");
                return;
            }
            if (output.index != 0) {
                generator.report_error("Invalid color output register index: %d", output.index);
                return;
            }
            write_vertex_color_output(output, "vfCol0", "out vec4 vfCol0;\n");
            return;
        }
        if (!is_fragment()) {
            return;
        }
        if (output.index < 0 || output.index >= color_registers) {
            generator.report_error("Invalid color output register index: %d", output.index);
            return;
        }
        if (!is_declared("fCol")) {
            if (explicit_layouts()) {
                source.append("layout(location = 0) ");
            }
            if (color_registers == 1) {
                source.append("out vec4 fCol;\n");
            } else {
                source.append(formatted("out vec4 [%d] fCol;\n", color_registers));
            }
            declare_name("fCol");
        }
        if (color_registers == 1) {
            add_plain_variable(output.name, "fCol");
            return;
        }
        add_plain_variable(output.name, formatted("fCol[%d]", output.index));
    }

    StateParameter const* find_state_parameter(ProgramParameterBinding binding) const {
        auto const found = std::find_if(STATE_PARAMETERS.begin(), STATE_PARAMETERS.end(),
                                        [&](StateParameter const& state_parameter) { return state_parameter.binding == binding; });
        return found == STATE_PARAMETERS.end() ? nullptr : &*found;
    }

    void write_state_parameters() {
        auto declared_any = false;
        for (auto const& parameter : program.parameters) {
            auto const* state_parameter = find_state_parameter(parameter.binding);
            if (state_parameter == nullptr) {
                continue;
            }
            if (!is_declared(state_parameter->name)) {
                declare_name(state_parameter->name);
                reflection.add_parameter(parameter.binding, parameter.count, parameter.index);
            } else if (parameter.binding == ProgramParameterBinding::user_vector) {
                reflection.add_parameter(parameter.binding, parameter.count, parameter.index);
            }
            if (parameter.binding == ProgramParameterBinding::user_vector) {
                add_variable(parameter.name, state_parameter->name, 4, parameter.count, false, parameter.index, VariableType::array);
            } else {
                add_variable(parameter.name, state_parameter->name, 4, parameter.count, false, -1, VariableType::vector);
            }
            declared_any = true;
        }
        if (!declared_any) {
            return;
        }
        source.append("layout (");
        write_block_binding(state_block_binding);
        source.append("std140) uniform ");
        source.append("ubStateGlobalParams");
        source.append(" {\n");
        for (auto const* member : STATE_BLOCK_MEMBERS) {
            source.append(member);
        }
        source.append("};\n");
    }

    void write_block_binding(std::size_t block_index) {
        if (options.vulkan) {
            source.append(formatted("set = 0, binding = %d, ", static_cast<std::int32_t>(block_index)));
            return;
        }
        auto const binding = options.uniform_block_bindings[block_index];
        if (explicit_layouts() && binding != -1) {
            source.append(formatted("binding=%d, ", binding));
        }
    }

    bool write_group_parameters() {
        ShaderUniformGroup group{.name = is_fragment() ? "ufStateParams" : "uvStateParams",
                                 .shader_type = is_fragment() ? ShaderType::fragment : ShaderType::vertex};
        for (auto const& parameter : program.parameters) {
            std::int32_t vector_count = 0;
            if (parameter.binding == ProgramParameterBinding::program_env) {
                vector_count = parameter.array_parameter ? parameter.count : 1;
            } else if (is_listed(parameter.binding, MATRIX_BINDINGS)) {
                vector_count = 4;
            } else if (is_listed(parameter.binding, SINGLE_VECTOR_BINDINGS)) {
                vector_count = 1;
            } else if (parameter.binding < ProgramParameterBinding::program_env || parameter.binding > ProgramParameterBinding::user_vector) {
                generator.report_error("Internal error: unknown param: %d", static_cast<std::int32_t>(parameter.binding));
                return false;
            } else {
                continue;
            }
            std::int32_t start = 0;
            auto const* name = generator.declare_group_item(parameter.binding, parameter.index, vector_count, group, start);
            if (name == nullptr) {
                continue;
            }
            add_variable(parameter.name, name, 4, vector_count, false, start, VariableType::array);
        }
        if (group.total_vector_count >= 1) {
            write_group_declaration(group);
        }
        return true;
    }

    bool uses_environment_range(ShaderUniformGroup const& group) const {
        return options.vulkan && static_cast<std::uint32_t>(group.total_vector_count) <= options.environment_range_vectors;
    }

    char const* environment_base_name() const {
        return is_fragment() ? "environment_fragment_base" : "environment_vertex_base";
    }

    void write_environment_range_declaration(ShaderUniformGroup& group) {
        group.block_name = "ubEnvironmentRange";
        group.environment_range = true;
        source.append("layout (set = 0, binding = 3, std140) uniform ubEnvironmentRange {\n  ");
        source.append(formatted("vec4 environment_vectors[%u];\n", options.environment_range_vectors));
        source.append("};\n");
        if (is_fragment()) {
            source.append(formatted("layout(location = %u) flat in uint environment_fragment_base;\n", options.environment_base_location));
        }
        reflection.uniform_groups.push_back(group);
        ranged_group = group;
    }

    void write_environment_bases_interface() {
        if (!options.vulkan || !is_vertex()) {
            return;
        }
        source.append("layout (push_constant) uniform ubEnvironmentBases {\n  uint environment_instanced_bases;\n};\n");
        source.append(formatted("layout(location = %u) flat out uint environment_fragment_base;\n", options.environment_base_location));
    }

    void write_environment_range_copy() {
        if (options.vulkan && is_vertex()) {
            source.append("  uint environment_bases = environment_instanced_bases == 0xffffffffu ? uint(gl_InstanceIndex) : environment_instanced_bases;\n");
            source.append("  uint environment_vertex_base = environment_bases & 0xffffu;\n");
            source.append("  environment_fragment_base = environment_bases >> 16;\n");
        }
        if (!ranged_group.has_value()) {
            return;
        }
        source.append(formatted("  vec4 %s", ranged_group->name.c_str()));
        source.append(formatted("[%d];\n", ranged_group->total_vector_count));
        for (std::int32_t vector = 0; vector < ranged_group->total_vector_count; ++vector) {
            source.append(formatted("  %s", ranged_group->name.c_str()));
            source.append(formatted("[%d] = environment_vectors[", vector));
            source.append(environment_base_name());
            source.append(formatted(" + %du];\n", vector));
        }
    }

    void write_group_declaration(ShaderUniformGroup& group) {
        ASSERT(!group.items.empty());
        if (uses_environment_range(group)) {
            write_environment_range_declaration(group);
            return;
        }
        if (uniform_blocks()) {
            group.block_name = is_fragment() ? "ubEnvLocalFragmentParams" : "ubEnvLocalVertexParams";
            source.append("layout (");
            write_block_binding(is_fragment() ? 2 : 1);
            source.append("std140) uniform ");
            source.append(group.block_name);
            source.append(" {\n  ");
        }
        source.append(options.vulkan ? "vec4 " : "uniform vec4 ");
        source.append(group.name);
        source.append(formatted("[%d];\n", group.total_vector_count));
        reflection.uniform_groups.push_back(group);
        if (uniform_blocks()) {
            source.append("};\n");
        }
    }

    void write_samplers() {
        for (auto const& sampler : program.samplers) {
            auto const name = formatted("sSampler%u", static_cast<std::uint32_t>(sampler.unit));
            auto const type = static_cast<VariableType>(sampler.type);
            char const* declaration = nullptr;
            switch (type) {
            case VariableType::sampler_2d:
                declaration = "uniform sampler2D ";
                break;
            case VariableType::sampler_shadow:
                declaration = "uniform sampler2DShadow ";
                break;
            case VariableType::sampler_2d_ms:
                declaration = "uniform sampler2DMS ";
                break;
            case VariableType::sampler_cube:
                declaration = "uniform samplerCube ";
                break;
            default:
                generator.report_error("Internal error: unknown sampler type: %d", static_cast<std::int32_t>(sampler.type));
                continue;
            }
            if (!is_declared(name.c_str())) {
                if (options.vulkan) {
                    source.append(formatted("layout(set = 1, binding = %d) ", sampler.unit));
                } else if (explicit_layouts()) {
                    source.append(formatted("layout(binding = %d) ", sampler.unit));
                }
                source.append(declaration);
                source.append(name);
                source.append(";\n");
                declare_name(name);
                reflection.bindings.push_back({.name = name, .value = sampler.unit, .type = ShaderBindingType::sampler});
            }
            auto const component_count = type == VariableType::sampler_shadow ? 1 : 4;
            add_variable(sampler.name, name, component_count, 1, sampler.level_zero, -1, type);
        }
    }

    void write_constants() {
        std::uint32_t index = 0;
        for (auto const& constant : program.constants) {
            auto const name = formatted("cConst%u", index);
            source.append("const vec4 ");
            source.append(name);
            source.append(" = vec4(");
            auto const& values = constant.values;
            if (values[0] != values[1] || values[0] != values[2] || values[0] != values[3]) {
                append_float_text(values[0], source);
                source.push_back(',');
                append_float_text(values[1], source);
                source.push_back(',');
                append_float_text(values[2], source);
                source.push_back(',');
                append_float_text(values[3], source);
            } else {
                append_float_text(values[0], source);
                source.push_back(',');
                append_float_text(values[0], source);
                source.push_back(',');
                append_float_text(values[0], source);
                source.push_back(',');
                append_float_text(values[0], source);
            }
            source.append(");\n");
            add_plain_variable(constant.name, name);
            ++index;
        }
    }

    void write_registers() {
        std::uint32_t index = 0;
        for (auto const& temporary : program.temporaries) {
            source.append("  vec4 ");
            auto const name = formatted("tmp%u", index);
            add_plain_variable(temporary, name);
            source.append(name);
            source.append(";\n");
            ++index;
        }
        index = 0;
        for (auto const& address_register : program.address_registers) {
            source.append("  ivec4 ");
            auto const name = formatted("addr%u", index);
            add_plain_variable(address_register, name);
            source.append(name);
            source.append(";\n");
            ++index;
        }
    }

    void write_vulkan_epilog() {
        if (!options.vulkan || !is_vertex()) {
            return;
        }
        if (options.convert_depth_range) {
            source.append("  gl_Position.z = (gl_Position.z + gl_Position.w) * 0.5;\n");
        }
        source.append("  gl_PointSize = 1.0;\n");
    }

    void write_condition(Instruction const& instruction, char const* comparison) {
        constexpr WriteMask SCALAR_MASK = {.component_count = 1, .components = {1, 0, 0, 0}};
        source.append("if(");
        generator.write_source(instruction.in_registers[0], SCALAR_MASK, source);
        source.append(comparison);
        generator.write_source(instruction.in_registers[1], SCALAR_MASK, source);
        source.append("){\n");
    }

    void write_instructions() {
        for (auto const& instruction : program.instructions) {
            source.append("  ");
            write_instruction(instruction);
        }
    }

    void write_instruction(Instruction const& instruction) {
        switch (instruction.opcode) {
        case Opcode::comment:
            source.append("// ");
            source.append(instruction.comment);
            source.push_back('\n');
            break;
        case Opcode::move:
            generator.emit_move(instruction, source);
            break;
        case Opcode::add:
            generator.emit_add(instruction, source);
            break;
        case Opcode::subtract:
            generator.emit_subtract(instruction, source);
            break;
        case Opcode::multiply:
            generator.emit_multiply(instruction, source);
            break;
        case Opcode::set_greater_equal:
            generator.emit_set_greater_equal(instruction, source);
            break;
        case Opcode::set_less_than:
            generator.emit_set_less_than(instruction, source);
            break;
        case Opcode::multiply_add:
            generator.emit_multiply_add(fused, instruction, source);
            break;
        case Opcode::reciprocal_square_root:
            generator.emit_reciprocal_square_root(instruction, source);
            break;
        case Opcode::reciprocal:
            generator.emit_reciprocal(instruction, source);
            break;
        case Opcode::exponent_base_two:
            generator.emit_exponent_base_two(instruction, source);
            break;
        case Opcode::logarithm_base_two:
            generator.emit_logarithm_base_two(instruction, source);
            break;
        case Opcode::fraction:
            generator.emit_fraction(instruction, source);
            break;
        case Opcode::lighting:
            generator.emit_lighting(instruction, source);
            break;
        case Opcode::absolute:
            generator.emit_absolute(instruction, source);
            break;
        case Opcode::compare:
            generator.emit_compare(instruction, source);
            break;
        case Opcode::kill:
            generator.emit_kill(instruction, source);
            break;
        case Opcode::discard:
            source.append("discard;\n");
            break;
        case Opcode::break_loop:
            source.append("break;\n");
            break;
        case Opcode::distance:
            generator.emit_distance(instruction, source);
            break;
        case Opcode::cross_product:
            generator.emit_cross_product(instruction, source);
            break;
        case Opcode::dot_product_2:
            generator.emit_dot_product(instruction, 2, source);
            break;
        case Opcode::dot_product_3:
            generator.emit_dot_product(instruction, 3, source);
            break;
        case Opcode::dot_product_4:
            generator.emit_dot_product(instruction, 4, source);
            break;
        case Opcode::minimum:
            generator.emit_minimum(instruction, source);
            break;
        case Opcode::maximum:
            generator.emit_maximum(instruction, source);
            break;
        case Opcode::power:
            generator.emit_power(instruction, source);
            break;
        case Opcode::texture_projected:
            generator.emit_texture_projected(instruction, source);
            break;
        case Opcode::texture:
            generator.emit_texture(instruction, source);
            break;
        case Opcode::texture_level:
            generator.emit_texture_level(instruction, source);
            break;
        case Opcode::texel_fetch_multisample:
            generator.emit_texel_fetch_multisample(instruction, source);
            break;
        case Opcode::texel_fetch:
            generator.emit_texel_fetch(instruction, source);
            break;
        case Opcode::linear_interpolation:
            generator.emit_linear_interpolation(instruction, source);
            break;
        case Opcode::mix:
            generator.emit_mix(instruction, source);
            break;
        case Opcode::repeat:
            generator.emit_repeat(instruction, source);
            break;
        case Opcode::end_repeat:
        case Opcode::end_if:
            source.append("}\n");
            break;
        case Opcode::if_greater:
            write_condition(instruction, ">");
            break;
        case Opcode::if_less:
            write_condition(instruction, "<");
            break;
        case Opcode::if_greater_equal:
            write_condition(instruction, ">=");
            break;
        case Opcode::if_less_equal:
            write_condition(instruction, "<=");
            break;
        case Opcode::if_equal:
            write_condition(instruction, "==");
            break;
        case Opcode::if_not_equal:
            write_condition(instruction, "!=");
            break;
        case Opcode::else_branch:
            source.append("}else{\n");
            break;
        default:
            generator.report_error("Internal error: unknown function: %d (opengl)", static_cast<std::int32_t>(instruction.opcode));
            break;
        }
    }

    static void append_float_text(float value, std::string& text) {
        ClassicLocaleScope const locale;
        std::string formatted;
        format_text(formatted, "%g", static_cast<double>(value));
        text.append(formatted);
    }
};
}

bool GLSLLowLevelShaderProgramCodeGenerator::generate(GLSLGeneratorOptions const& options, LowLevelShaderProgram const& program, std::string& source,
                                                      ShaderReflection& reflection) {
    return Generation(*this, options, program, source, reflection).run();
}
}
