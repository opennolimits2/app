#include "engine/render_program_parser.hpp"

#include "engine/allege.hpp"
#include "engine/bison_grammar.hpp"
#include "engine/boolean_and_render_program_expr.hpp"
#include "engine/boolean_not_render_program_expr.hpp"
#include "engine/environment_state.hpp"
#include "engine/environment_state_request.hpp"
#include "engine/error_object.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/high_level_shader_program.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/numbered_source.hpp"
#include "engine/param_list.hpp"
#include "engine/render_pass.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shader_preprocessor.hpp"
#include "engine/shader_program.hpp"
#include "engine/string_tools.hpp"
#include "engine/texture_binding.hpp"
#include "engine/uniform_buffer_item.hpp"
#include "engine/universal_render_program.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace engine {
namespace {
constexpr BisonGrammar RENDER_PROGRAM_GRAMMAR = {
    .final_state = 4,
    .last_table_index = 545,
    .default_action = -386,
    .token_symbol_count = 151,
    .maximum_token = 392,
};

std::int32_t line_at(nlvm::ParserLocation const* locations, std::ptrdiff_t offset) {
    return locations[offset].first_line;
}
}

RenderProgramParser::RenderProgramParser() = default;

RenderProgramParser::~RenderProgramParser() {
    clear();
}

void RenderProgramParser::clear() {
    intern_objects.clear();
    program = nullptr;
    condition = nullptr;
    material = nullptr;
    job = nullptr;
    directory.reset();
    texture_unit = -1;
}

void RenderProgramParser::record_error(std::int32_t line, char const* message) {
    lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
    SimpleStringParser::record_error(&location, message);
}

void RenderProgramParser::check_vertex_format() {
    for (auto const format : program->vertex_format.array_formats) {
        if (format != VertexArrayFormat::none) {
            return;
        }
    }
    record_error(0, "Invalid vertex format: No arrays specified");
}

bool RenderProgramParser::parse(JobState& job_state, char const* text, FilePath const& path, UniversalRenderProgram& universal_program,
                                Material* used_material, ShaderDefineSet const* defines) {
    clear();
    std::string preprocessed;
    program = &universal_program;
    material = used_material;
    job = &job_state;
    vertex_defines_stack.clear();
    vertex_defines_stack.emplace_back();
    fragment_defines_stack.clear();
    fragment_defines_stack.emplace_back();
    std::unique_ptr<ShaderPreprocessor> preprocessor;
    if (defines != nullptr) {
        if (vertex_defines_stack.empty()) {
            Tools::intern_error("invalid defines stack top");
        }
        if (&vertex_defines_stack.back() != &defines->geometry) {
            vertex_defines_stack.back().values = defines->geometry.values;
        }
        if (fragment_defines_stack.empty()) {
            Tools::intern_error("invalid defines stack top");
        }
        if (&fragment_defines_stack.back() != &defines->fragment) {
            fragment_defines_stack.back().values = defines->fragment.values;
        }
        preprocessor = std::make_unique<ShaderPreprocessor>();
        preprocessor->set_defines(defines->vertex);
    }
    if (!path.text.empty()) {
        directory = std::make_unique<FilePath>();
        path.get_directory(*directory);
        select_source(path);
    }
    auto grammar_result = BisonResult::accepted;
    auto reports = false;
    auto parsed = true;
    if (preprocessor != nullptr) {
        std::string source(text);
        parsed = preprocessor->process(source, preprocessed, path);
    } else {
        preprocessed.assign(text);
    }
    if (parsed) {
        scanner = std::make_unique<RenderProgramScanner>();
        scanner->parser = this;
        begin_input(preprocessed.c_str(), path);
        grammar_result = RENDER_PROGRAM_GRAMMAR.run_bison_grammar<RenderProgramValue, std::int16_t>(
            render_program_grammar_tables(),
            [&](RenderProgramValue& value, nlvm::ParserLocation& location) {
                auto& token_scanner = *scanner;
                auto const token = token_scanner.scan();
                value = token_scanner.value;
                location = token_scanner.location;
                return token;
            },
            [&](std::int32_t rule, RenderProgramValue& value, RenderProgramValue* values, nlvm::ParserLocation const* locations) {
                reduce(rule, value, values, locations);
            },
            [&](nlvm::ParserLocation const& location, char const* message) { record_error(location.first_line, message); });
        end_input();
        scanner.reset();
        if (grammar_result == BisonResult::accepted) {
            check_vertex_format();
        }
        reports = has_error;
    } else {
        reports = preprocessor->has_error();
        if (reports) {
            record_error(0, preprocessor->error_text().c_str());
        }
        grammar_result = has_error ? BisonResult::aborted : BisonResult::accepted;
    }
    if (has_error) {
        report_messages(job_state);
        reports = true;
    }
    if (reports) {
        auto const original_options = ListingOption{};
        log_detail("RenderProgramDumpOrg...\n%s\n...RenderProgramDumpOrg\n", numbered_source(text, &original_options).c_str());
        if (preprocessed != text) {
            auto const preprocessed_options = ListingOption{};
            log_detail("RenderProgramDumpPreprocessed...\n%s\n...RenderProgramDumpPreprocessed\n",
                       numbered_source(preprocessed.c_str(), &preprocessed_options).c_str());
        }
    }
    program = nullptr;
    material = nullptr;
    job = nullptr;
    return grammar_result == BisonResult::accepted && !has_error;
}

void RenderProgramParser::reduce(std::int32_t rule, RenderProgramValue& result, RenderProgramValue* values, nlvm::ParserLocation const* locations) {
    switch (rule) {
    case 8:
        add_vertex_array(values[-4].code, values[-3].integer, values[-1].swizzle);
        break;
    case 14:
        begin_condition(values[-1].condition);
        break;
    case 15:
        end_condition();
        break;
    case 16:
        set_cutout_count(values[-1].integer);
        break;
    case 21:
        begin_pass(line_at(locations, -5), values[-1].arrays, values[-3].text);
        break;
    case 22:
        end_pass();
        break;
    case 23: {
        auto* list = create_array_list();
        result.arrays = add_array(values[0].array_entry.type, values[0].array_entry.index, list);
        break;
    }
    case 24:
        result.arrays = add_array(values[-2].array_entry.type, values[-2].array_entry.index, values[0].arrays);
        break;
    case 25:
    case 26:
        result.array_entry = {.type = values[-2].integer, .index = values[0].integer};
        break;
    case 27:
    case 180:
    case 184:
    case 205:
        result.integer = 0;
        break;
    case 28:
    case 149:
    case 181:
    case 186:
    case 206:
        result.integer = 1;
        break;
    case 29:
    case 150:
    case 182:
    case 187:
        result.integer = 2;
        break;
    case 30:
    case 151:
    case 183:
        result.integer = 3;
        break;
    case 31:
    case 152:
        result.integer = 4;
        break;
    case 32:
    case 153:
        result.integer = 5;
        break;
    case 33:
    case 154:
        result.integer = 6;
        break;
    case 34:
    case 155:
    case 185:
        result.integer = 7;
        break;
    case 35:
    case 156:
        result.integer = 8;
        break;
    case 36:
    case 157:
        result.integer = 9;
        break;
    case 37:
    case 158:
        result.integer = 10;
        break;
    case 38:
    case 159:
        result.integer = 11;
        break;
    case 39:
    case 160:
        result.integer = 12;
        break;
    case 40:
    case 161:
        result.integer = 13;
        break;
    case 41:
    case 162:
        result.integer = 14;
        break;
    case 42:
    case 163:
        result.integer = 15;
        break;
    case 47:
        start_texture();
        break;
    case 48:
        next_texture();
        break;
    case 49:
        select_texture_unit(values[-2].integer);
        break;
    case 50:
        set_texture(values[-2].texture.reference, values[-2].texture.index, true);
        break;
    case 51:
        load_texture(values[-2].text, true);
        break;
    case 52:
        set_texture(values[-2].texture.reference, values[-2].texture.index, false);
        break;
    case 53:
        load_texture(values[-2].text, false);
        break;
    case 54:
        foreach_light();
        break;
    case 55:
        foreach_three_lights();
        break;
    case 56:
        foreach_spot_shadow_light();
        break;
    case 57:
        foreach_spot_cookie_light();
        break;
    case 58:
        foreach_spot_shadow_cookie_light();
        break;
    case 59:
        set_vertex_program_file(values[-2].text);
        break;
    case 60:
        set_fragment_program_file(values[-2].text);
        break;
    case 61:
        use_material_high_level_shader();
        break;
    case 62:
        load_high_level_shader(line_at(locations, -4), values[-2].text);
        break;
    case 64:
        set_multiplicative_blend();
        break;
    case 65:
        set_alpha_blend();
        break;
    case 66:
        set_additive_blend();
        break;
    case 67:
        set_blend(values[-4].code, values[-2].code);
        break;
    case 68:
        set_color_buffer_count(values[-2].integer);
        break;
    case 69:
        set_sampler(values[-6].text, values[-4].integer, values[-2].integer);
        break;
    case 70:
        use_texture_sampler(values[-4].integer, values[-2].integer);
        break;
    case 71:
        add_environment_state(line_at(locations, -6), false, values[-4].text, values[-2].integer, nullptr);
        break;
    case 72:
        add_environment_state(line_at(locations, -8), false, values[-6].text, values[-4].integer, values[-2].parameters);
        break;
    case 73:
        add_environment_state(line_at(locations, -6), true, values[-4].text, values[-2].integer, nullptr);
        break;
    case 74:
        add_environment_state(line_at(locations, -8), true, values[-6].text, values[-4].integer, values[-2].parameters);
        break;
    case 75:
        add_high_level_uniform(line_at(locations, -8), values[-6].text, values[-4].text, values[-2].text, nullptr);
        break;
    case 76:
        add_high_level_uniform(line_at(locations, -10), values[-8].text, values[-6].text, values[-4].text, values[-2].parameters);
        break;
    case 78:
        set_texture_name(values[-2].text);
        break;
    case 79:
        disable_culling();
        break;
    case 80:
        enable_polygon_offset();
        break;
    case 81:
        disable_sort();
        break;
    case 82:
        set_depth_compare_equal();
        break;
    case 83:
        set_depth_compare_always();
        break;
    case 84:
        set_depth_compare_less_equal();
        break;
    case 85:
        set_depth_compare_less();
        break;
    case 86:
        disable_depth_writes();
        break;
    case 87:
        mark_texture_unit();
        break;
    case 88:
        fixed_function_call(values[-8].float_number, values[-6].float_number, values[-4].float_number, values[-2].float_number);
        break;
    case 89:
        set_color_mask(values[-10].integer, values[-8].integer != 0, values[-6].integer != 0, values[-4].integer != 0, values[-2].integer != 0);
        break;
    case 90:
        add_vertex_parameter(line_at(locations, -4), 0, 0, values[-2].integer);
        break;
    case 91:
        add_vertex_parameter(line_at(locations, -8), values[-6].integer, values[-4].integer, values[-2].integer);
        break;
    case 92:
        add_fragment_parameter(line_at(locations, -4), 0, 0, values[-2].integer);
        break;
    case 93:
        add_fragment_parameter(line_at(locations, -8), values[-6].integer, values[-4].integer, values[-2].integer);
        break;
    case 94:
        add_define(0, values[-2].text, "");
        break;
    case 95:
        add_define(0, values[-4].text, values[-2].text);
        break;
    case 96:
        add_define(1, values[-2].text, "");
        break;
    case 97:
        add_define(1, values[-4].text, values[-2].text);
        break;
    case 98:
        add_define(2, values[-2].text, "");
        break;
    case 99:
        add_define(2, values[-4].text, values[-2].text);
        break;
    case 100:
        enable_stencil();
        break;
    case 104:
        set_stencil_function(static_cast<CompareFunction>(values[-6].code), values[-4].integer, values[-2].integer);
        break;
    case 105:
        set_stencil_operations(values[-6].code, values[-4].code, values[-2].code);
        break;
    case 106:
        begin_high_level_shader();
        break;
    case 110:
        add_high_level_item(line_at(locations, -4), values[-2].text, nullptr, nullptr, nullptr);
        break;
    case 111:
        add_high_level_item(line_at(locations, -6), values[-4].text, values[-2].text, nullptr, nullptr);
        break;
    case 112:
        add_high_level_item(line_at(locations, -8), values[-6].text, values[-4].text, values[-2].text, nullptr);
        break;
    case 113:
        add_high_level_item(line_at(locations, -10), values[-8].text, values[-6].text, values[-4].text, values[-2].text);
        break;
    case 114:
        set_uniform_buffer(line_at(locations, -6), false, values[-4].text, values[-1].uniform_buffer_items);
        break;
    case 115:
        set_uniform_buffer(line_at(locations, -6), true, values[-4].text, values[-1].uniform_buffer_items);
        break;
    case 117:
        result.uniform_buffer_items = append_uniform_buffer_item(values[-1].uniform_buffer_items, values[0].uniform_buffer_item);
        break;
    case 118: {
        auto* list = create_uniform_buffer_item_list();
        result.uniform_buffer_items = append_uniform_buffer_item(list, values[0].uniform_buffer_item);
        break;
    }
    case 119:
        result.uniform_buffer_item = create_uniform_buffer_item(line_at(locations, -4), values[-2].text, -1);
        break;
    case 120:
        result.uniform_buffer_item = create_uniform_buffer_item(line_at(locations, -6), values[-4].text, values[-2].integer);
        break;
    case 121:
        result.parameters = create_parameter_list(values[0].number);
        break;
    case 122:
        result.parameters = append_parameter_value(values[-2].parameters, values[0].number);
        break;
    case 123:
        result.texture = {.reference = 0, .index = values[0].integer};
        break;
    case 124:
        result.texture = {.reference = 1, .index = engine_texture_index(line_at(locations, 0), values[0].integer)};
        break;
    case 125:
        result.texture = {.reference = 2, .index = values[0].integer};
        break;
    case 126:
        result.texture = {.reference = 1, .index = global_texture_index(line_at(locations, -1), values[-1].text)};
        break;
    case 127:
    case 140:
        result.code = 4;
        break;
    case 128:
    case 132:
    case 135:
    case 137:
    case 177:
        result.code = 1;
        break;
    case 129:
        result.code = 6;
        break;
    case 130:
        result.code = 9;
        break;
    case 131:
    case 134:
    case 136:
    case 176:
        result.code = 0;
        break;
    case 133:
    case 138:
    case 178:
        result.code = 2;
        break;
    case 139:
    case 179:
        result.code = 3;
        break;
    case 141: {
        auto const source = values[0].integer;
        result.swizzle = {{{.source = source, .component = 0}, {.source = source, .component = 1}, {.source = source, .component = 2}, {.source = source, .component = 3}}};
        break;
    }
    case 142:
        result.swizzle = {values[-7].swizzle_entry, values[-5].swizzle_entry, values[-3].swizzle_entry, values[-1].swizzle_entry};
        break;
    case 143:
        result.swizzle = {values[-5].swizzle_entry, values[-3].swizzle_entry, values[-1].swizzle_entry, {}};
        break;
    case 144:
        result.swizzle = {values[-3].swizzle_entry, values[-1].swizzle_entry, {}, {}};
        break;
    case 145:
        result.swizzle = {values[-1].swizzle_entry, {}, {}, {}};
        break;
    case 146:
        result.swizzle_entry = {.source = values[-2].integer, .component = values[0].code};
        break;
    case 147:
        result.swizzle_entry = {};
        if (values[0].integer != 0) {
            record_error(line_at(locations, 0), "Constant must be 0");
        }
        break;
    case 148:
        result.swizzle_entry = {};
        if (values[0].number != 0.0) {
            record_error(line_at(locations, 0), "Constant must be 0");
        }
        break;
    case 164:
    case 165:
    case 166:
    case 167:
    case 168:
    case 169:
    case 170:
    case 171:
    case 172:
    case 173:
    case 174:
    case 175:
        result.integer = rule - 148;
        break;
    case 190:
        result.condition = create_boolean_and(values[-2].condition, "&&", values[0].condition);
        break;
    case 192:
        result.condition = create_boolean_not("!", values[0].condition);
        break;
    case 193:
        result.condition = values[-1].condition;
        break;
    case 195:
        result.condition = create_ground_fog_expression();
        break;
    case 196:
        result.condition = create_shadow_expression();
        break;
    case 197:
        result.condition = create_has_point_spot_lights_expression();
        break;
    case 198:
        result.condition = create_has_spot_shadow_lights_expression();
        break;
    case 199:
        result.condition = create_has_spot_cookie_lights_expression();
        break;
    case 200:
        result.condition = create_has_spot_shadow_cookie_lights_expression();
        break;
    case 201:
        result.condition = create_has_additional_lights_expression();
        break;
    case 202:
        result.number = static_cast<double>(values[0].integer);
        break;
    case 204:
        result.float_number = static_cast<float>(values[0].number);
        break;
    case 208:
        result.text = concatenate_texts(values[-1].text, values[0].text);
        break;
    default:
        break;
    }
}

void RenderProgramParser::add_environment_state(std::int32_t line, bool fragment, char const* name, std::int32_t index,
                                                renderprogramparser::ParamList const* parameters) {
    auto* pass = current_pass();
    if (pass == nullptr) {
        record_error(line, "EnvState only valid inside pass");
        return;
    }
    if (index < 0) {
        record_error(line, "Negative env param");
        return;
    }
    renderprogramparser::EnvironmentStateRequest request;
    resolve_environment_state(&request, line, name, parameters);
    if (request.failed) {
        return;
    }
    auto& states = fragment ? pass->fragment_environment_states : pass->vertex_environment_states;
    states.emplace_back(request.state, index, request.register_count, request.parameters);
}

void RenderProgramParser::add_high_level_uniform(std::int32_t line, char const* state_name, char const* uniform_name, char const* block_name,
                                                 renderprogramparser::ParamList const* parameters) {
    auto* pass = current_pass();
    if (pass == nullptr) {
        record_error(line, "HighLevelUniform only valid inside pass");
        return;
    }
    renderprogramparser::EnvironmentStateRequest request;
    resolve_environment_state(&request, line, state_name, parameters);
    if (request.failed) {
        return;
    }
    auto& binding = pass->uniform_block_bindings.emplace_back(UniformBlockBinding{.name = uniform_name,
                                                                                  .block_name = block_name,
                                                                                  .state = request.state,
                                                                                  .parameter_index = static_cast<std::uint32_t>(request.register_count),
                                                                                  .parameters = {}});
    binding.parameters = request.parameters;
}

namespace {
constexpr std::int32_t VECTOR_COMPONENT_COUNT = 4;

constexpr std::int32_t NO_ARRAY = -1;

constexpr char DIRECTORY_SEPARATOR = '/';

struct ShaderLanguageName {
    char const* name = nullptr;
    HighLevelShaderLanguage language{};
};

constexpr std::array SHADER_LANGUAGE_NAMES = {
    ShaderLanguageName{.name = "E_GLSL_1_5", .language = HighLevelShaderLanguage::glsl_1_50},
    ShaderLanguageName{.name = "E_GLSL_3_3", .language = HighLevelShaderLanguage::glsl_3_30},
    ShaderLanguageName{.name = "E_GLSL_4_0", .language = HighLevelShaderLanguage::glsl_4_00},
    ShaderLanguageName{.name = "E_HLSL_3_0", .language = HighLevelShaderLanguage::hlsl_3_0},
    ShaderLanguageName{.name = "E_HLSL_4_0", .language = HighLevelShaderLanguage::hlsl_4_0},
};

std::int32_t argument_count(char const* first, char const* second, char const* third) {
    if (first == nullptr) {
        return 0;
    }
    if (second == nullptr) {
        return 1;
    }
    return third == nullptr ? 2 : 3;
}

bool is_item(char const* item, char const* name) {
    return compare_case_insensitive(item, name) == 0;
}
}

HighLevelShaderLanguage RenderProgramParser::shader_language(std::int32_t line, char const* name) {
    for (auto const& language : SHADER_LANGUAGE_NAMES) {
        if (std::strcmp(name, language.name) == 0) {
            return language.language;
        }
    }
    record_error(line, "unknown shaderType in addFormatSwitch");
    return HighLevelShaderLanguage{};
}

void RenderProgramParser::load_high_level_code(std::int32_t line, HighLevelShaderDescription& description, char const* file) {
    FilePath base;
    if (directory) {
        base.assign(*directory);
    }
    std::string code;
    FilePath path(file);
    if (path.text.c_str()[0] != DIRECTORY_SEPARATOR) {
        path.assign(base);
        path.append_component(file);
    }
    {
        JobState loading;
        if (load_text_file(loading, path, code, true)) {
            description.set_stage_text(ShaderStage::vertex, &code);
            description.set_stage_text(ShaderStage::pixel, &code);
        } else {
            std::string const error = loading.content().first_error_message;
            if (!error.empty()) {
                lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
                SimpleStringParser::record_error(&location, error);
            }
        }
        description.set_path(path);
    }
}

void RenderProgramParser::add_high_level_item(std::int32_t line, char const* item, char const* first, char const* second, char const* third) {
    auto* pass = current_pass();
    if (pass == nullptr || pass->high_level_description.get() == nullptr) {
        record_error(line, "not inside HLShader desc");
        return;
    }
    auto& description = *pass->high_level_description.get();
    auto const count = argument_count(first, second, third);
    if (is_item(item, "InputAttribVS") && count == 1) {
        description.declare_attribute(first, VECTOR_COMPONENT_COUNT);
    } else if (is_item(item, "InterpolatorVSPS") && count == 1) {
        description.declare_varying(first, VECTOR_COMPONENT_COUNT, NO_ARRAY);
    } else if (is_item(item, "FormatSwitch") && count == 2) {
        auto const language = shader_language(line, first);
        if (language != HighLevelShaderLanguage{}) {
            description.set_target(language, second, false);
        }
    } else if (is_item(item, "Tex2DPS") && count == 1) {
        description.declare_texture(first);
    } else if (is_item(item, "Define") && count == 1) {
        description.add_stage_define(ShaderStage::vertex, first);
        description.add_stage_define(ShaderStage::pixel, first);
    } else if (is_item(item, "StdDefines") && count == 0) {
        description.request_native_viewport_top_down(ShaderStage::vertex);
        description.request_native_viewport_top_down(ShaderStage::pixel);
    } else if (is_item(item, "Float234Defines") && count == 0) {
        description.define_hlsl_vector_types(ShaderStage::vertex);
        description.define_hlsl_vector_types(ShaderStage::pixel);
    } else if (is_item(item, "DoPreprocessing") && count == 0) {
        description.set_preprocess(true);
    } else if (is_item(item, "NoOptimizationsAtAll") && count == 0) {
        description.set_stage_flag_two(ShaderStage::vertex);
        description.set_stage_flag_two(ShaderStage::pixel);
        description.set_stage_flag_one(ShaderStage::vertex);
        description.set_stage_flag_one(ShaderStage::pixel);
        description.set_stage_flag_eight(ShaderStage::vertex);
        description.set_stage_flag_eight(ShaderStage::pixel);
    } else if (is_item(item, "PrefixVS") && count == 1) {
        description.set_stage_source_text(ShaderStage::vertex, first);
    } else if (is_item(item, "PrefixPS") && count == 1) {
        description.set_stage_source_text(ShaderStage::pixel, first);
    } else if (is_item(item, "MainVS") && count == 1) {
        std::string code(first);
        description.set_vertex_code(&code);
    } else if (is_item(item, "MainPS") && count == 2) {
        std::string code(first);
        description.set_pixel_code(&code, second, false);
    } else if (is_item(item, "MainPS") && count == 3) {
        auto const truth = std::strcmp(third, "true");
        if (truth != 0 && std::strcmp(third, "false") != 0) {
            std::string message("Invalid MainPS parametern: ");
            message.append(third);
            lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
            SimpleStringParser::record_error(&location, message);
        }
        std::string code(first);
        description.set_pixel_code(&code, second, truth == 0);
    } else if (is_item(item, "CodeFromFile") && count == 1) {
        load_high_level_code(line, description, first);
    } else {
        std::string message("unknown high level item");
        message.append(": ");
        message.append(item);
        message.append(" with ");
        message.append(std::to_string(count));
        message.append(" parameters");
        lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
        SimpleStringParser::record_error(&location, message);
    }
}

namespace {
constexpr std::int32_t NO_UNIFORM_SIZE = -1;
}

struct HighLevelXmlState {
    std::string text;
    std::string second_text;
};

bool RenderProgramParser::add_uniform_buffers(std::int32_t line, HighLevelShaderDescription& description, XMLTagElement const& shader,
                                              char const* tag, ShaderStage stage, HighLevelXmlState& state) {
    auto buffers = shader.tag_elements(tag);
    while (auto* buffer_element = buffers.next()) {
        if (!buffer_element->get_attribute("name", state.text)) {
            record_error(line, "missing name in uniformBuffer");
            return false;
        }
        auto* buffer = description.add_constant_buffer(stage, state.text.c_str());
        auto uniforms = buffer_element->tag_elements("uniform");
        while (auto* uniform = uniforms.next()) {
            if (!uniform->get_attribute("name", state.text)) {
                record_error(line, "missing name in uniform");
                return false;
            }
            state.second_text.clear();
            auto size = NO_UNIFORM_SIZE;
            uniform->get_int32_attribute("size", size);
            buffer->declare_uniform(state.text.c_str(), size);
        }
    }
    return true;
}

bool RenderProgramParser::read_high_level_shader(std::int32_t line, HighLevelShaderDescription& description, XMLTagElement const& shader,
                                                 FilePath const& folder) {
    HighLevelXmlState state;
    if (shader.has_tag_element("addFloat234Defines")) {
        description.define_hlsl_vector_types(ShaderStage::vertex);
        description.define_hlsl_vector_types(ShaderStage::pixel);
    }
    if (shader.has_tag_element("doPreprocessing")) {
        description.set_preprocess(true);
    }
    if (shader.get_tag_text("prefixVS", state.text)) {
        description.set_stage_source(ShaderStage::vertex, &state.text);
    }
    if (shader.get_tag_text("prefixPS", state.text)) {
        description.set_stage_source(ShaderStage::pixel, &state.text);
    }
    if (shader.get_tag_text("code", state.text)) {
        description.set_stage_text(ShaderStage::vertex, &state.text);
        description.set_stage_text(ShaderStage::pixel, &state.text);
    } else if (shader.get_tag_text("codeFromFile", state.text)) {
        FilePath code_path(state.text);
        if (code_path.text.c_str()[0] != DIRECTORY_SEPARATOR) {
            code_path.assign(folder);
            code_path.append_component(state.text.c_str());
        }
        JobState loading;
        if (load_text_file(loading, code_path, state.text, true)) {
            description.set_stage_text(ShaderStage::vertex, &state.text);
            description.set_stage_text(ShaderStage::pixel, &state.text);
        }
        description.set_path(code_path);
    }
    auto attributes = shader.tag_elements("inputAttributeVS");
    while (auto* attribute = attributes.next()) {
        if (attribute->get_text(state.text)) {
            description.declare_attribute(state.text.c_str(), VECTOR_COMPONENT_COUNT);
        }
    }
    auto varyings = shader.tag_elements("interpolatorVSPS");
    while (auto* varying = varyings.next()) {
        if (varying->get_text(state.text)) {
            description.declare_varying(state.text.c_str(), VECTOR_COMPONENT_COUNT, NO_ARRAY);
        }
    }
    auto textures = shader.tag_elements("tex2dPS");
    while (auto* texture = textures.next()) {
        if (texture->get_text(state.text)) {
            description.declare_texture(state.text.c_str());
        }
    }
    auto switches = shader.tag_elements("addFormatSwitch");
    while (auto* format_switch = switches.next()) {
        if (!format_switch->get_attribute("shaderType", state.text)) {
            record_error(line, "missing shaderType attribute in addFormatSwitch");
            return false;
        }
        auto const language = shader_language(line, state.text.c_str());
        if (language == HighLevelShaderLanguage{}) {
            return false;
        }
        if (format_switch->get_text(state.second_text)) {
            description.set_target(language, state.second_text.c_str(), false);
        }
    }
    if (!add_uniform_buffers(line, description, shader, "uniformBufferVS", ShaderStage::vertex, state) ||
        !add_uniform_buffers(line, description, shader, "uniformBufferPS", ShaderStage::pixel, state)) {
        return false;
    }
    auto const* vertex = shader.find_tag_element("mainVS");
    if (vertex == nullptr) {
        record_error(line, "missing mainVS");
        return false;
    }
    state.text.clear();
    vertex->get_text(state.text);
    description.copy_vertex_code(state.text);
    auto const* pixel = shader.find_tag_element("mainPS");
    if (pixel == nullptr) {
        record_error(line, "missing mainPS");
        return false;
    }
    auto uses_fragment_coordinate = false;
    if (!pixel->get_attribute("outCol", state.second_text)) {
        record_error(line, "missing outCol in mainPS");
        return false;
    }
    pixel->get_bool_attribute("usesFragCoord", uses_fragment_coordinate);
    state.text.clear();
    pixel->get_text(state.text);
    description.copy_pixel_code(state.text, state.second_text.c_str(), uses_fragment_coordinate);
    return true;
}

void RenderProgramParser::load_high_level_shader(std::int32_t line, char const* file) {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    FilePath path(file);
    if (path.text.c_str()[0] != DIRECTORY_SEPARATOR && directory) {
        FilePath combined(*directory);
        combined.append_path(path);
        combined.swap(path);
    }
    XMLDocumentScope scope;
    auto error = scope.document.load_path(path);
    if (error != nullptr) {
        lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
        report_error(&location, "cannot load xml file: %s: %s", path.text.c_str(), error->what());
        return;
    }
    auto const* root = scope.document.root.get();
    auto const* shader = root != nullptr && root->name == "root" ? root->find_tag_element("highlevelshader") : nullptr;
    if (shader == nullptr) {
        record_error(line, "xml file with wrong format");
        return;
    }
    FilePath folder(path);
    folder.reduce_to_directory();
    auto* created = new HighLevelShaderDescription();
    IntrusivePointer<HighLevelShaderDescription> description(created);
    description->set_path(path);
    if (!read_high_level_shader(line, *description.get(), *shader, folder)) {
        return;
    }
    pass->high_level_description = description;
}

namespace {
constexpr std::size_t maximum_texture_states = 0x7ffffffe;

constexpr std::int32_t TEXTURE_UNIT_COUNT = 16;

constexpr std::uint32_t COLOR_BUFFER_COUNT_LIMIT = 6;

constexpr std::int32_t STENCIL_VALUE_LIMIT = 0x100;

TextureBinding* binding_for_unit(RenderPass& pass, std::int32_t unit) {
    for (auto& binding : pass.texture_bindings) {
        if (binding.unit == unit) {
            return &binding;
        }
    }
    return nullptr;
}

void set_blend_factors(RenderPass* pass, BlendFactor source, BlendFactor destination) {
    if (pass == nullptr) {
        return;
    }
    pass->blend = true;
    pass->source_blend = source;
    pass->destination_blend = destination;
}

void set_depth_compare(RenderPass* pass, CompareFunction function) {
    if (pass != nullptr) {
        pass->depth_compare = function;
    }
}
}

RenderPass* RenderProgramParser::current_pass() const {
    if (program == nullptr || program->passes.size() == 0) {
        return nullptr;
    }
    return program->passes[program->passes.size() - 1].get();
}

void RenderProgramParser::disable_sort() {
    if (program != nullptr) {
        program->sort_order = SortOrder::sort;
    }
}

void RenderProgramParser::start_texture() {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    if (!pass->texture_bindings.empty()) {
        record_error(0, "Invalid startTex");
        return;
    }
    texture_unit = 0;
    pass->add_texture(0);
}

void RenderProgramParser::next_texture() {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    if (pass->texture_bindings.empty()) {
        record_error(0, "Invalid nextTex");
        return;
    }
    if (pass->texture_bindings.size() == maximum_texture_states) {
        throw_runtime_exception("Too many tex states");
    }
    texture_unit = pass->texture_bindings.back().unit + 1;
    pass->add_texture(texture_unit);
}

void RenderProgramParser::select_texture_unit(std::int32_t unit) {
    if (static_cast<std::uint32_t>(unit) >= static_cast<std::uint32_t>(TEXTURE_UNIT_COUNT)) {
        throw_runtime_exception("Invalid tex unit");
    }
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    texture_unit = unit;
    if (binding_for_unit(*pass, unit) != nullptr) {
        return;
    }
    if (pass->texture_bindings.size() == maximum_texture_states) {
        throw_runtime_exception("Too many tex states");
    }
    pass->add_texture(unit);
}

void RenderProgramParser::mark_texture_unit() {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    if (auto* binding = binding_for_unit(*pass, texture_unit)) {
        binding->no_sampler_from_texture = true;
    }
}

void RenderProgramParser::set_multiplicative_blend() {
    set_blend_factors(current_pass(), BlendFactor::destination_color, BlendFactor::zero);
}

void RenderProgramParser::set_blend(std::uint8_t source, std::uint8_t destination) {
    set_blend_factors(current_pass(), static_cast<BlendFactor>(source), static_cast<BlendFactor>(destination));
}

void RenderProgramParser::set_alpha_blend() {
    set_blend_factors(current_pass(), BlendFactor::source_alpha, BlendFactor::one_minus_source_alpha);
}

void RenderProgramParser::set_additive_blend() {
    set_blend_factors(current_pass(), BlendFactor::one, BlendFactor::one);
}

void RenderProgramParser::set_foreach_light(PassLightType light_type) {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    if (pass->light_type != PassLightType::none) {
        record_error(0, "Multiple Foreach cmd");
        return;
    }
    pass->light_type = light_type;
}

void RenderProgramParser::foreach_light() {
    set_foreach_light(PassLightType::light);
}

void RenderProgramParser::foreach_three_lights() {
    set_foreach_light(PassLightType::three_lights);
}

void RenderProgramParser::foreach_spot_shadow_light() {
    set_foreach_light(PassLightType::spot_shadow_light);
}

void RenderProgramParser::foreach_spot_cookie_light() {
    set_foreach_light(PassLightType::spot_cookie_light);
}

void RenderProgramParser::foreach_spot_shadow_cookie_light() {
    set_foreach_light(PassLightType::spot_shadow_cookie_light);
}

void RenderProgramParser::set_cutout_count(std::int32_t count) {
    if (program != nullptr) {
        program->cutout_count = static_cast<std::uint32_t>(count);
    }
}

void RenderProgramParser::begin_condition(renderprogramparser::StateExpr const* expression) {
    if (condition != nullptr) {
        record_error(0, "Unexpected if");
        return;
    }
    condition = expression;
}

void RenderProgramParser::end_condition() {
    condition = nullptr;
}

void RenderProgramParser::enable_stencil() {
    if (auto* pass = current_pass()) {
        pass->stencil = true;
    }
}

void RenderProgramParser::set_stencil_operations(std::uint8_t fail, std::uint8_t depth_fail, std::uint8_t depth_pass) {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    pass->stencil_fail = static_cast<StencilOperation>(fail);
    pass->stencil_depth_fail = static_cast<StencilOperation>(depth_fail);
    pass->stencil_depth_pass = static_cast<StencilOperation>(depth_pass);
}

void RenderProgramParser::set_stencil_function(CompareFunction function, std::int32_t reference, std::int32_t mask) {
    if (static_cast<std::uint32_t>(reference) >= static_cast<std::uint32_t>(STENCIL_VALUE_LIMIT)) {
        record_error(0, "stencilFunc ref out of bounds");
    }
    if (static_cast<std::uint32_t>(mask) >= static_cast<std::uint32_t>(STENCIL_VALUE_LIMIT)) {
        record_error(0, "stencilFunc mask out of bounds");
    }
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    pass->stencil_compare = function;
    pass->stencil_reference = static_cast<std::uint8_t>(reference);
    pass->stencil_mask = static_cast<std::uint8_t>(mask);
}

void RenderProgramParser::disable_culling() {
    if (auto* pass = current_pass()) {
        pass->disable_culling = true;
    }
}

void RenderProgramParser::enable_polygon_offset() {
    if (auto* pass = current_pass()) {
        pass->polygon_offset = true;
    }
}

void RenderProgramParser::set_depth_compare_equal() {
    set_depth_compare(current_pass(), CompareFunction::equal);
}

void RenderProgramParser::set_depth_compare_always() {
    set_depth_compare(current_pass(), CompareFunction::always);
}

void RenderProgramParser::set_depth_compare_less_equal() {
    set_depth_compare(current_pass(), CompareFunction::less_equal);
}

void RenderProgramParser::set_depth_compare_less() {
    set_depth_compare(current_pass(), CompareFunction::less);
}

void RenderProgramParser::disable_depth_writes() {
    if (auto* pass = current_pass()) {
        pass->disable_depth_writes = true;
    }
}

void RenderProgramParser::set_color_mask(std::int32_t buffer, bool red, bool green, bool blue, bool alpha) {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    if (static_cast<std::uint32_t>(buffer) >= 5) {
        record_error(0, "colorMask buffer index out of bounds");
        return;
    }
    auto& mask = pass->color_masks[static_cast<std::size_t>(buffer)];
    mask = with_flag(mask, ColorChannelMask::red, red);
    mask = with_flag(mask, ColorChannelMask::green, green);
    mask = with_flag(mask, ColorChannelMask::blue, blue);
    mask = with_flag(mask, ColorChannelMask::alpha, alpha);
}

void RenderProgramParser::set_color_buffer_count(std::int32_t count) {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    if (static_cast<std::uint32_t>(count) >= COLOR_BUFFER_COUNT_LIMIT) {
        record_error(0, "numColorBuffers out of bounds");
        return;
    }
    pass->color_attachment_count = static_cast<std::uint8_t>(count);
}

renderprogramparser::StateExpr* RenderProgramParser::create_boolean_not(char const* operation, renderprogramparser::StateExpr const* operand) {
    if (std::strcmp(operation, "!") != 0) {
        return nullptr;
    }
    return add_intern_object(std::make_unique<BooleanNotRenderProgramExpr>(operand));
}

renderprogramparser::StateExpr* RenderProgramParser::create_boolean_and(renderprogramparser::StateExpr const* left, char const* operation,
                                                                        renderprogramparser::StateExpr const* right) {
    if (std::strcmp(operation, "&&") != 0) {
        return nullptr;
    }
    return add_intern_object(std::make_unique<BooleanAndRenderProgramExpr>(left, right));
}

renderprogramparser::ArrayList* RenderProgramParser::create_array_list() {
    return add_intern_object(std::make_unique<renderprogramparser::ArrayList>());
}

renderprogramparser::ArrayList* RenderProgramParser::add_array(std::int32_t type, std::int32_t index, renderprogramparser::ArrayList* list) {
    list->entries.emplace(list->entries.begin(), renderprogramparser::ArrayEntry{.type = type, .index = index});
    return list;
}

namespace {
constexpr std::uint32_t VERTEX_ARRAY_TYPE_COUNT = 16;

constexpr std::uint32_t VERTEX_ARRAY_INDEX_COUNT = 32;

struct RenderPassName {
    char const* name = nullptr;
    std::uint32_t identifier = 0;
};

constexpr std::array RENDER_PASS_NAMES = {
    RenderPassName{.name = "deferredPass", .identifier = 4},
    RenderPassName{.name = "forwardPass", .identifier = 1},
    RenderPassName{.name = "depthShadowPass", .identifier = 2},
    RenderPassName{.name = "depthTexturePass", .identifier = 3},
    RenderPassName{.name = "detectSRGBPass", .identifier = 12},
    RenderPassName{.name = "postFXPass", .identifier = 5},
    RenderPassName{.name = "othersPass", .identifier = 16},
    RenderPassName{.name = "resolveDepthTexturePass", .identifier = 7},
    RenderPassName{.name = "emissionTexOnlyPass", .identifier = 13},
    RenderPassName{.name = "postFXWithDSPass", .identifier = 8},
    RenderPassName{.name = "coverageBufferPass", .identifier = 9},
    RenderPassName{.name = "diffuseDecalPass", .identifier = 6},
    RenderPassName{.name = "computeMotionVecsPass", .identifier = 15},
};
}

void RenderProgramParser::begin_pass(std::int32_t line, renderprogramparser::ArrayList* arrays, char const* name) {
    std::array<std::int32_t, VERTEX_ARRAY_TYPE_COUNT> attribute_arrays;
    attribute_arrays.fill(-1);
    std::uint32_t identifier = 0;
    if (name == nullptr) {
        name = "<null>";
    } else if (auto const pass_name = std::ranges::find_if(RENDER_PASS_NAMES, [name](RenderPassName const& entry) { return std::strcmp(name, entry.name) == 0; });
               pass_name != RENDER_PASS_NAMES.end()) {
        identifier = pass_name->identifier;
        for (auto const& entry : arrays->entries) {
            auto const type = static_cast<std::uint32_t>(entry.type);
            if (type >= VERTEX_ARRAY_TYPE_COUNT) {
                record_error(line, "Unknown array type");
                return;
            }
            if (attribute_arrays[type] != -1) {
                record_error(line, "Array already assigned");
                return;
            }
            if (static_cast<std::uint32_t>(entry.index) >= VERTEX_ARRAY_INDEX_COUNT) {
                record_error(line, "Array index out of bounds");
                return;
            }
            attribute_arrays[type] = entry.index;
        }
        vertex_defines_stack.emplace_back();
        fragment_defines_stack.emplace_back();
        auto* pass = program->passes.emplace_back(std::make_unique<RenderPass>()).get();
        pass->color_attachment_count = 1;
        pass->vertex_attribute_arrays = attribute_arrays;
        pass->pass_flags = static_cast<RenderTargetAttachmentBit>(identifier);
        pass->state_flags = RenderTargetAttachmentBit::frame_buffer_usage;
        if (condition != nullptr) {
            RenderTargetAttachmentBit required{};
            RenderTargetAttachmentBit excluded{};
            condition->collect_flags(required, excluded);
            pass->pass_flags |= required;
            pass->state_flags = (excluded | pass->state_flags) | required;
        }
        return;
    }
    lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
    report_error(&location, "Unknown render pass id: %s", name);
}

void RenderProgramParser::end_pass() {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    pass->vertex_defines.merge_defines_stack(vertex_defines_stack);
    if (vertex_defines_stack.empty()) {
        Tools::intern_error("invalid defines stack pop");
    }
    vertex_defines_stack.pop_back();
    pass->fragment_defines.merge_defines_stack(fragment_defines_stack);
    if (fragment_defines_stack.empty()) {
        Tools::intern_error("invalid defines stack pop");
    }
    fragment_defines_stack.pop_back();
}

namespace {
constexpr std::uint32_t VERTEX_ARRAY_LIMIT = 32;

constexpr std::uint8_t last_component_format = 4;

constexpr std::uint8_t PACKED_ELEMENT_LIMIT = 0x40;

constexpr std::uint8_t SPLIT_ELEMENT_LIMIT = 0x3d;

constexpr std::size_t COMPONENT_COUNT = 4;

constexpr std::array<std::uint8_t, 28> VERTEX_SEMANTICS = {1,  2,  4,  5,  6,  7,  18, 19, 20, 21, 22, 23, 24, 25,
                                                           26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 8,  9};
}

void RenderProgramParser::add_vertex_array(std::uint8_t component_format, std::int32_t index, renderprogramparser::Swizzle const& swizzle) {
    if (static_cast<std::uint32_t>(index) >= VERTEX_ARRAY_LIMIT) {
        record_error(0, "Vertex Array index out of bounds");
        return;
    }
    auto& format = program->vertex_format.array_formats[static_cast<std::size_t>(index)];
    if (format != VertexArrayFormat::none) {
        record_error(0, "Vertex Array already assigned");
        return;
    }
    std::array<bool, COMPONENT_COUNT> uses_component{true, false, false, false};
    if (component_format <= last_component_format) {
        format = static_cast<VertexArrayFormat>(component_format + 1);
        for (std::size_t component = 1; component < COMPONENT_COUNT; ++component) {
            uses_component[component] = component_format >= component;
        }
    }
    std::array<std::uint8_t, COMPONENT_COUNT> semantics{};
    std::array<std::uint8_t, COMPONENT_COUNT> broadcasts{};
    for (std::size_t component = 0; component < COMPONENT_COUNT; ++component) {
        auto const source = static_cast<std::uint32_t>(swizzle[component].source);
        semantics[component] = source >= VERTEX_SEMANTICS.size() ? 1 : VERTEX_SEMANTICS[source];
        auto const swizzled_component = swizzle[component].component;
        if (component == 0) {
            if (swizzled_component >= 1 && swizzled_component <= 3) {
                record_error(0, "Unsupported swizzle");
            }
            continue;
        }
        if (swizzled_component == component) {
            broadcasts[component] = 0;
        } else if (swizzled_component == 0) {
            broadcasts[component] = 1;
        } else if (swizzled_component <= 3) {
            record_error(0, "Unsupported swizzle");
        }
    }
    if (has_error) {
        return;
    }
    auto& elements = program->vertex_elements;
    auto const array = static_cast<std::uint32_t>(static_cast<std::uint8_t>(index));
    if (semantics[0] == semantics[1] && semantics[0] == semantics[2] && semantics[0] == semantics[3] && broadcasts[1] == 0 && broadcasts[2] == 0 &&
        broadcasts[3] == 0) {
        if (elements.element_count >= PACKED_ELEMENT_LIMIT) {
            record_error(0, "Too many VERTEX formats");
            return;
        }
        elements.add_element(semantics[0], false, array, VertexElementComponents::all);
        return;
    }
    if (elements.element_count >= SPLIT_ELEMENT_LIMIT) {
        record_error(0, "Too many VERTEX formats");
        return;
    }
    if (component_format > last_component_format) {
        return;
    }
    for (std::size_t component = 0; component < COMPONENT_COUNT; ++component) {
        if (!uses_component[component]) {
            return;
        }
        elements.add_element(semantics[component], broadcasts[component] != 0, array, static_cast<VertexElementComponents>(component));
    }
}

namespace {
constexpr std::uint32_t ENGINE_TEXTURE_COUNT = 16;

constexpr std::int32_t FIRST_ENGINE_TEXTURE = 0x2f;

constexpr std::uint32_t last_filter_type = 3;

enum class TextureReference : std::uint8_t {
    extra = 0,
    engine = 1,
    queued = 2,
};

struct GlobalTexture {
    char const* name = nullptr;
    std::int32_t index = 0;
};

constexpr std::array GLOBAL_TEXTURES = {
    GlobalTexture{.name = "refractiontex", .index = 0},
    GlobalTexture{.name = "refractiondepthtex", .index = 2},
    GlobalTexture{.name = "reflectiontex", .index = 1},
    GlobalTexture{.name = "shadowdepthtex0", .index = 3},
    GlobalTexture{.name = "shadowdepthtex1", .index = 4},
    GlobalTexture{.name = "shadowdepthtex2", .index = 5},
    GlobalTexture{.name = "globalEyeDepthTex", .index = 6},
    GlobalTexture{.name = "globalSkyboxCubeTex", .index = 8},
    GlobalTexture{.name = "CurLight_Spot_CookieTex", .index = 14},
    GlobalTexture{.name = "CurLight_SpotShadow_DepthTex", .index = 13},
};
}

TextureBinding* RenderProgramParser::current_binding() const {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return nullptr;
    }
    for (auto& binding : pass->texture_bindings) {
        if (binding.unit == texture_unit) {
            return &binding;
        }
    }
    return nullptr;
}

namespace {
void assign_high_level_description(RenderPass& pass, HighLevelShaderDescription* description) {
    if (description != pass.high_level_description.get()) {
        pass.high_level_description = IntrusivePointer<HighLevelShaderDescription>::retained(description);
    }
}
}

void RenderProgramParser::fixed_function_call(float, float, float, float) {
    Tools::intern_error("fixed function call");
}

void RenderProgramParser::set_texture(std::uint8_t reference, std::int32_t index, bool) {
    auto* binding = current_binding();
    if (binding == nullptr) {
        return;
    }
    switch (static_cast<TextureReference>(reference)) {
    case TextureReference::queued:
        binding->type = TextureBindingType::queued_pair;
        binding->value = static_cast<std::uint32_t>(index);
        break;
    case TextureReference::engine:
        binding->type = TextureBindingType::texture_slot;
        binding->value = static_cast<std::uint32_t>(index);
        break;
    case TextureReference::extra:
        binding->set_extra_texture(index, material);
        break;
    }
}

void RenderProgramParser::set_texture_name(char const* name) {
    if (auto* binding = current_binding()) {
        binding->name.assign(name);
    }
}

void RenderProgramParser::add_define(std::int32_t stage, char const* name, char const* value) {
    if (static_cast<std::uint32_t>(stage) <= 1 && !vertex_defines_stack.empty()) {
        vertex_defines_stack.back().define_with_text(name, value);
    }
    if ((static_cast<std::uint32_t>(stage) & ~std::uint32_t{2}) == 0 && !fragment_defines_stack.empty()) {
        fragment_defines_stack.back().define_with_text(name, value);
    }
}

renderprogramparser::UniformBufferItem* RenderProgramParser::create_uniform_buffer_item(std::int32_t, char const* name, std::int32_t count) {
    return add_intern_object(std::make_unique<renderprogramparser::UniformBufferItem>(name, count));
}

renderprogramparser::UniformBufferItemList* RenderProgramParser::create_uniform_buffer_item_list() {
    return add_intern_object(std::make_unique<renderprogramparser::UniformBufferItemList>());
}

renderprogramparser::UniformBufferItemList* RenderProgramParser::append_uniform_buffer_item(renderprogramparser::UniformBufferItemList* list,
                                                                                           renderprogramparser::UniformBufferItem* item) {
    list->items.push_back(item);
    return list;
}

renderprogramparser::ParamList* RenderProgramParser::create_parameter_list(double value) {
    return add_intern_object(std::make_unique<renderprogramparser::ParamList>(value));
}

renderprogramparser::ParamList* RenderProgramParser::append_parameter_value(renderprogramparser::ParamList* list, double value) {
    list->values.push_back(value);
    return list;
}

std::int32_t RenderProgramParser::engine_texture_index(std::int32_t line, std::int32_t index) {
    if (static_cast<std::uint32_t>(index) < ENGINE_TEXTURE_COUNT) {
        return index + FIRST_ENGINE_TEXTURE;
    }
    lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
    report_error(&location, "Index out of range: %d", index);
    return FIRST_ENGINE_TEXTURE;
}

std::int32_t RenderProgramParser::global_texture_index(std::int32_t line, char const* name) {
    for (auto const& global : GLOBAL_TEXTURES) {
        if (compare_case_insensitive(global.name, name) == 0) {
            return global.index;
        }
    }
    lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
    report_error(&location, "Unknown global texture: %s", name);
    return FIRST_ENGINE_TEXTURE;
}

char const* RenderProgramParser::concatenate_texts(char const* first, char const* second) {
    std::string text;
    if (first != nullptr) {
        text.append(first);
    }
    if (second != nullptr) {
        text.append(second);
    }
    return intern_text(text.data(), text.size(), false);
}

void RenderProgramParser::use_texture_sampler(std::int32_t filter, std::int32_t clamp_mask) {
    auto* binding = current_binding();
    if (binding == nullptr) {
        record_error(0, "Invalid useTexSampler");
        return;
    }
    if (binding->sampler_enabled) {
        record_error(0, "Invalid too many useTexSampler");
        return;
    }
    if (static_cast<std::uint32_t>(filter) > last_filter_type) {
        record_error(0, "Invalid sampler filter type");
        return;
    }
    binding->no_sampler_from_texture = true;
    binding->sampler_enabled = true;
    binding->filter_level = static_cast<SamplerFilterType>(filter + 1);
    binding->clamp_s = (clamp_mask & 1) != 0;
    binding->clamp_t = ((clamp_mask >> 1) & 1) != 0;
    binding->clamp_r = ((clamp_mask >> 2) & 1) != 0;
}

void RenderProgramParser::set_sampler(char const* name, std::int32_t filter, std::int32_t clamp_mask) {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    if (current_binding() != nullptr) {
        record_error(0, "Invalid setSampler");
        return;
    }
    if (name[0] == 0) {
        record_error(0, "Invalid sampler identifier");
        return;
    }
    if (static_cast<std::uint32_t>(filter) > last_filter_type) {
        record_error(0, "Invalid sampler filter type");
        return;
    }
    auto& sampler = pass->sampler_bindings.emplace_back();
    sampler.name.assign(name);
    sampler.filter_level = static_cast<SamplerFilterType>(filter + 1);
    sampler.clamp_s = (clamp_mask & 1) != 0;
    sampler.clamp_t = ((clamp_mask >> 1) & 1) != 0;
    sampler.clamp_r = ((clamp_mask >> 2) & 1) != 0;
}

void RenderProgramParser::begin_high_level_shader() {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    IntrusivePointer<HighLevelShaderProgram> const created{new HighLevelShaderProgram()};
    assign_high_level_description(*pass, created.get());
}

void RenderProgramParser::use_material_high_level_shader() {
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    if (material == nullptr || material->high_level_program() == nullptr) {
        record_error(0, "Material has no high level shader description");
        return;
    }
    assign_high_level_description(*pass, material->high_level_program());
}

void RenderProgramParser::set_uniform_buffer(std::int32_t line, bool fragment, char const* name,
                                             renderprogramparser::UniformBufferItemList const* items) {
    auto* pass = current_pass();
    if (pass == nullptr || pass->high_level_description.get() == nullptr) {
        record_error(line, "not inside HLShader desc");
        return;
    }
    auto* program_description = pass->high_level_description.get();
    auto* buffer = program_description->add_constant_buffer(fragment ? ShaderStage::pixel : ShaderStage::vertex, name);
    for (auto const* item : items->items) {
        buffer->declare_uniform(item->name.c_str(), item->count);
    }
}

namespace {
constexpr TextureFlag file_texture_load_flags = TextureFlag::mipmaps;

void set_program_file(FilePath const* directory, FilePath& program_path, char const* path) {
    program_path.assign_text(path);
    if (program_path.text.c_str()[0] == '/' || program_path.protocol_separator() != -1) {
        return;
    }
    if (directory == nullptr || directory->text.empty()) {
        return;
    }
    program_path.assign(*directory);
    FilePath relative(path);
    program_path.append_path(relative);
}
}

void RenderProgramParser::add_queue_parameter(std::vector<QueueParameter> RenderPass::*parameters, std::int32_t line,
                                              std::int32_t environment_index, std::int32_t parameter_index, std::int32_t count) {
    if (count <= 0) {
        record_error(line, "Param count must be > 0");
        return;
    }
    auto* pass = current_pass();
    if (pass == nullptr) {
        return;
    }
    (pass->*parameters)
        .push_back({.environment_index = static_cast<std::uint32_t>(environment_index), .parameter_index = static_cast<std::uint32_t>(parameter_index),
                    .count = count});
}

void RenderProgramParser::set_vertex_program_file(char const* path) {
    if (auto* pass = current_pass()) {
        set_program_file(directory.get(), pass->vertex_path, path);
    }
}

void RenderProgramParser::set_fragment_program_file(char const* path) {
    if (auto* pass = current_pass()) {
        set_program_file(directory.get(), pass->fragment_path, path);
    }
}

void RenderProgramParser::load_texture(char const* path, bool cube_map) {
    auto* binding = current_binding();
    if (binding == nullptr) {
        return;
    }
    std::vector<FilePath> files;
    files.resize(1);
    files.front().assign_text(path);
    auto const load_flags = file_texture_load_flags;
    binding->load(*job, cube_map, files, &load_flags, PixelFormat::rgba8, false, false, 0.0f);
}

void RenderProgramParser::add_vertex_parameter(std::int32_t line, std::int32_t environment_index, std::int32_t parameter_index, std::int32_t count) {
    add_queue_parameter(&RenderPass::vertex_queue_parameters, line, environment_index, parameter_index, count);
}

void RenderProgramParser::add_fragment_parameter(std::int32_t line, std::int32_t environment_index, std::int32_t parameter_index, std::int32_t count) {
    add_queue_parameter(&RenderPass::fragment_queue_parameters, line, environment_index, parameter_index, count);
}
}
