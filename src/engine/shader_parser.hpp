#pragma once

#include "engine/file_path.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "engine/shader_core.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace engine {

struct JobState;
struct ShaderScanner;

struct ShaderParserRegister {
    ShaderCoreRegisterType type;
    std::int32_t index;
};

struct ShaderParserValue {
    std::array<float, 4> vector{};
    std::int32_t integer = 0;
    float number = 0;
    char const* identifier = nullptr;
    ShaderCoreOperand* operand = nullptr;
    std::vector<ShaderCoreOperand*>* arguments = nullptr;
    ShaderParserRegister shader_register{};
};

struct ShaderParser : SimpleStringParser {
    std::unique_ptr<ShaderScanner> scanner;
    std::unique_ptr<ShaderCore> core;
    std::int32_t tex_unit_count = 0;
    bool physically_based = false;

    ShaderParser();
    ~ShaderParser() override;

    void clear();

    bool parse(JobState* job, FilePath const& path, std::string const& text, std::int32_t texture_unit_count, bool physically_based_mode);
    void fixup_constraints();
    void check_semantic();
    void check_arguments(ShaderCoreInstruction const& instruction);
    std::unique_ptr<ShaderCore> take_result(bool falls_back_to_default);

    ShaderCoreInstructionType parse_function(std::int32_t line, char const* name);
    ShaderCoreInstructionType move_instruction() const;
    ShaderCoreRegisterType result_register() const;
    ShaderCoreRegisterType emission_register() const;
    ShaderCoreRegisterType specular_register() const;
    ShaderCoreRegisterType ambient_register() const;
    ShaderCoreRegisterType color_register() const;
    ShaderCoreRegisterType metallic_register() const;
    ShaderCoreRegisterType smoothness_register() const;
    ShaderCoreRegisterType roughness_register() const;
    ShaderCoreRegisterType temporary_register(std::int32_t line, std::int32_t index);
    ShaderCoreRegisterType texture_register(std::int32_t line, std::int32_t index);
    ShaderCoreRegisterType entity_register(std::int32_t line, std::int32_t index);

    ShaderCoreOperand* create_constant_operand(std::int32_t line, float value);
    ShaderCoreOperand* create_vector_operand(std::int32_t line, std::array<float, 4> const& values, std::uint32_t swizzle_code);
    ShaderCoreOperand* create_register_operand(std::int32_t line, ShaderParserRegister const& source, std::uint32_t swizzle_code);
    bool decode_swizzle(std::int32_t line, std::uint32_t swizzle_code, ShaderCoreOperand& operand);
    bool decode_mask(std::int32_t line, std::uint32_t mask_code, ComponentMask& mask);
    std::uint32_t parse_components(std::int32_t line, char const* text, bool is_swizzle);
    std::vector<ShaderCoreOperand*>* create_arguments(ShaderCoreOperand* operand);
    std::vector<ShaderCoreOperand*>* prepend_argument(std::vector<ShaderCoreOperand*>* arguments, ShaderCoreOperand* operand);
    void add_instruction(std::int32_t line, ShaderParserRegister const& output, std::uint32_t mask_code, ShaderCoreInstructionType function,
                         std::vector<ShaderCoreOperand*>* arguments);
    BisonResult parse_shader_grammar();
    void reduce_rule(std::int32_t rule, ShaderParserValue& result, ShaderParserValue const* right, nlvm::ParserLocation const* right_locations);
    void report_shader_grammar_error(nlvm::ParserLocation const* location, char const* message);

private:
    static bool is_indexed_register(ShaderCoreRegisterType type);
    static std::optional<std::array<float, 4>> folded_constant(ShaderCoreInstructionType type, ShaderCoreOperand const* first,
                                                               ShaderCoreOperand const* second);
};

struct ShaderGrammarTables {
    std::int8_t const* actions = nullptr;
    std::int8_t const* translations = nullptr;
    std::int8_t const* checks = nullptr;
    std::int8_t const* entries = nullptr;
    std::int8_t const* default_rules = nullptr;
    std::int8_t const* rule_lengths = nullptr;
    std::int8_t const* rule_symbols = nullptr;
    std::int8_t const* goto_offsets = nullptr;
    std::int8_t const* default_gotos = nullptr;
};

ShaderGrammarTables const& shader_grammar_tables();

}
