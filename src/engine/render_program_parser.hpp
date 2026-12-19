#pragma once

#include "engine/file_path.hpp"
#include "engine/flex_lexer.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/pass_light_type.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "engine/state_expr.hpp"
#include "engine/render_program_expression.hpp"
#include "engine/shader_defines.hpp"
#include "engine/render_pass.hpp"
#include "engine/texture_binding.hpp"
#include "engine/universal_render_program.hpp"
#include "engine/environment_state_request.hpp"
#include "engine/uniform_buffer_item.hpp"
#include "engine/param_list.hpp"
#include "engine/render_program_flex_lexer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace engine {
struct HighLevelXmlState;
struct RenderPass;
struct XMLTagElement;
}

namespace engine::renderprogramparser {

struct ArrayEntry {
    std::int32_t type = 0;
    std::int32_t index = 0;
};

struct ArrayList : InternObject {
    std::vector<ArrayEntry> entries;
};

struct SwizzleEntry {
    std::int32_t source = 0;
    std::uint8_t component = 0;
};

using Swizzle = std::array<SwizzleEntry, 4>;

struct TextureSelection {
    std::uint8_t reference = 0;
    std::int32_t index = 0;
};

struct UniformBufferItemList : InternObject {
    std::vector<UniformBufferItem*> items;
};

}

namespace engine {

struct JobState;
struct Material;
struct ShaderDefineSet;
struct UniversalRenderProgram;
struct RenderProgramParser;

struct RenderProgramValue {
    std::int32_t integer = 0;
    double number = 0.0;
    float float_number = 0.0f;
    std::uint8_t code = 0;
    char const* text = nullptr;
    renderprogramparser::ArrayEntry array_entry;
    renderprogramparser::TextureSelection texture;
    renderprogramparser::SwizzleEntry swizzle_entry;
    renderprogramparser::Swizzle swizzle;
    renderprogramparser::ArrayList* arrays = nullptr;
    renderprogramparser::StateExpr const* condition = nullptr;
    renderprogramparser::ParamList* parameters = nullptr;
    renderprogramparser::UniformBufferItemList* uniform_buffer_items = nullptr;
    renderprogramparser::UniformBufferItem* uniform_buffer_item = nullptr;
};

struct RenderProgramScanner : ScannerBase<RenderProgramFlexLexer> {
    RenderProgramValue value;
    nlvm::ParserLocation location = {.first_line = 1, .first_column = 1, .last_line = 1, .last_column = 1};
    RenderProgramParser* parser = nullptr;

    RenderProgramScanner();

    std::int32_t scan() override;
    std::optional<std::int32_t> run_action(std::int32_t action);

    std::int32_t wrap() override;
    std::int32_t read_input(char* buffer, std::int32_t size) override;
    void write_output(char const* buffer, std::int32_t size) override;
    void report_lexer_error(char const* message) override;
    void update_location(char const* text, std::size_t length);
    std::int32_t parse_integer(char const* text);
    void set_current_line_and_file(char const* text, std::int32_t length);
};

struct RenderProgramGrammarTables {
    std::int16_t const* actions = nullptr;
    std::uint8_t const* translations = nullptr;
    std::int16_t const* checks = nullptr;
    std::int16_t const* entries = nullptr;
    std::uint8_t const* default_rules = nullptr;
    std::int8_t const* rule_lengths = nullptr;
    std::uint8_t const* rule_symbols = nullptr;
    std::int16_t const* goto_offsets = nullptr;
    std::int16_t const* default_gotos = nullptr;
};

struct alignas(16) RenderProgramParser : SimpleStringParser {
    std::unique_ptr<RenderProgramScanner> scanner;
    std::unique_ptr<FilePath> directory;
    std::vector<std::unique_ptr<renderprogramparser::InternObject>> intern_objects;
    renderprogramparser::StateExpr const* condition = nullptr;
    std::vector<ShaderDefines> vertex_defines_stack;
    std::vector<ShaderDefines> fragment_defines_stack;
    UniversalRenderProgram* program = nullptr;
    Material* material = nullptr;
    JobState* job = nullptr;
    std::int32_t texture_unit = -1;

    RenderProgramParser();
    ~RenderProgramParser() override;

    void clear();
    bool parse(JobState& job_state, char const* text, FilePath const& path, UniversalRenderProgram& universal_program, Material* used_material,
               ShaderDefineSet const* defines);
    void reduce(std::int32_t rule, RenderProgramValue& result, RenderProgramValue* values, nlvm::ParserLocation const* locations);
    void check_vertex_format();
    void record_error(std::int32_t line, char const* message);
    RenderPass* current_pass() const;
    template <typename Object>
    Object* add_intern_object(std::unique_ptr<Object> object) {
        auto* const added = object.get();
        intern_objects.push_back(std::move(object));
        return added;
    }

    void add_vertex_array(std::uint8_t component_format, std::int32_t index, renderprogramparser::Swizzle const& swizzle);
    void fixed_function_call(float first, float second, float third, float fourth);
    void disable_sort();
    void start_texture();
    void next_texture();
    void select_texture_unit(std::int32_t unit);
    void mark_texture_unit();
    void set_multiplicative_blend();
    void set_blend(std::uint8_t source, std::uint8_t destination);
    void set_alpha_blend();
    void set_additive_blend();
    void set_foreach_light(PassLightType light_type);
    void foreach_light();
    void foreach_three_lights();
    void foreach_spot_shadow_light();
    void foreach_spot_cookie_light();
    void foreach_spot_shadow_cookie_light();
    void begin_pass(std::int32_t line, renderprogramparser::ArrayList* arrays, char const* name);
    void end_pass();
    void set_texture(std::uint8_t type, std::int32_t index, bool cube_map);
    void load_texture(char const* path, bool cube_map);
    void set_texture_name(char const* name);
    void set_vertex_program_file(char const* path);
    void set_fragment_program_file(char const* path);
    void use_material_high_level_shader();
    void begin_high_level_shader();
    void add_high_level_item(std::int32_t line, char const* item, char const* first, char const* second, char const* third);
    HighLevelShaderLanguage shader_language(std::int32_t line, char const* name);
    void load_high_level_code(std::int32_t line, HighLevelShaderDescription& description, char const* file);
    void set_uniform_buffer(std::int32_t line, bool fragment, char const* name, renderprogramparser::UniformBufferItemList const* items);
    void load_high_level_shader(std::int32_t line, char const* path);
    void add_vertex_parameter(std::int32_t line, std::int32_t first, std::int32_t second, std::int32_t count);
    void add_fragment_parameter(std::int32_t line, std::int32_t first, std::int32_t second, std::int32_t count);
    void add_environment_state(std::int32_t line, bool fragment, char const* name, std::int32_t index, renderprogramparser::ParamList const* parameters);
    void add_high_level_uniform(std::int32_t line, char const* state_name, char const* uniform_name, char const* block_name,
                                renderprogramparser::ParamList const* parameters);
    void set_sampler(char const* name, std::int32_t filter, std::int32_t clamp_mask);
    void use_texture_sampler(std::int32_t filter, std::int32_t clamp_mask);
    void add_define(std::int32_t stage, char const* name, char const* value);
    void set_cutout_count(std::int32_t count);
    void begin_condition(renderprogramparser::StateExpr const* expression);
    void end_condition();
    void enable_stencil();
    void set_stencil_operations(std::uint8_t fail, std::uint8_t depth_fail, std::uint8_t depth_pass);
    void set_stencil_function(CompareFunction function, std::int32_t reference, std::int32_t mask);
    void disable_culling();
    void enable_polygon_offset();
    void set_depth_compare_equal();
    void set_depth_compare_always();
    void set_depth_compare_less_equal();
    void set_depth_compare_less();
    void disable_depth_writes();
    void set_color_mask(std::int32_t buffer, bool red, bool green, bool blue, bool alpha);
    void set_color_buffer_count(std::int32_t count);
    renderprogramparser::ArrayList* create_array_list();
    renderprogramparser::ArrayList* add_array(std::int32_t type, std::int32_t index, renderprogramparser::ArrayList* list);
    renderprogramparser::UniformBufferItemList* create_uniform_buffer_item_list();
    renderprogramparser::UniformBufferItemList* append_uniform_buffer_item(renderprogramparser::UniformBufferItemList* list,
                                                                           renderprogramparser::UniformBufferItem* item);
    renderprogramparser::UniformBufferItem* create_uniform_buffer_item(std::int32_t line, char const* name, std::int32_t count);
    renderprogramparser::ParamList* create_parameter_list(double value);
    renderprogramparser::ParamList* append_parameter_value(renderprogramparser::ParamList* list, double value);
    std::int32_t engine_texture_index(std::int32_t line, std::int32_t index);
    std::int32_t global_texture_index(std::int32_t line, char const* name);
    renderprogramparser::StateExpr* create_boolean_and(renderprogramparser::StateExpr const* left, char const* operation,
                                                       renderprogramparser::StateExpr const* right);
    renderprogramparser::StateExpr* create_boolean_not(char const* operation, renderprogramparser::StateExpr const* operand);
    renderprogramparser::StateExpr* create_ground_fog_expression();
    renderprogramparser::StateExpr* create_shadow_expression();
    renderprogramparser::StateExpr* create_has_point_spot_lights_expression();
    renderprogramparser::StateExpr* create_has_spot_shadow_lights_expression();
    renderprogramparser::StateExpr* create_has_spot_cookie_lights_expression();
    renderprogramparser::StateExpr* create_has_spot_shadow_cookie_lights_expression();
    renderprogramparser::StateExpr* create_has_additional_lights_expression();
    char const* concatenate_texts(char const* first, char const* second);
    void resolve_environment_state(renderprogramparser::EnvironmentStateRequest* request, std::int32_t line, char const* name,
                                   renderprogramparser::ParamList const* parameters);
    bool add_uniform_buffers(std::int32_t line, HighLevelShaderDescription& description, XMLTagElement const& shader, char const* tag,
                             ShaderStage stage, HighLevelXmlState& state);
    bool read_high_level_shader(std::int32_t line, HighLevelShaderDescription& description, XMLTagElement const& shader, FilePath const& folder);
    template <typename Expression>
    Expression* create_plain_expression();
    void add_queue_parameter(std::vector<QueueParameter> RenderPass::* parameters, std::int32_t line, std::int32_t environment_index,
                             std::int32_t parameter_index, std::int32_t count);
    TextureBinding* current_binding() const;
};

bool render_pass_identifier(char const* name, std::uint32_t* identifier);

RenderProgramGrammarTables const& render_program_grammar_tables();
FlexTables const& render_program_scanner_tables();

}
