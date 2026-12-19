#include "engine/shader_parser.hpp"

#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "engine/shader_scanner.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
using lowlevelshader::parser::ParserLocation;

constexpr std::size_t MAXIMUM_INSTRUCTION_COUNT = 128;
constexpr std::uint32_t TEMPORARY_REGISTER_COUNT = 4;
constexpr std::uint32_t TEXTURE_REGISTER_COUNT = 4;
constexpr std::uint32_t ENTITY_REGISTER_COUNT = 16;
constexpr std::uint32_t component_count = 4;
constexpr std::uint32_t COMPONENT_CODE_MASK = 0xf;
constexpr std::size_t MESSAGE_SIZE = 0x100;
constexpr std::array<char, 4> COMPONENT_LETTERS = {'r', 'g', 'b', 'a'};

constexpr std::int32_t final_state = 17;
constexpr std::int32_t LAST_TABLE_INDEX = 80;
constexpr std::int32_t TOKEN_SYMBOL_COUNT = 25;
constexpr std::int32_t default_action = -29;
constexpr std::int32_t MAXIMUM_TOKEN = 271;
constexpr std::int32_t EMPTY_TOKEN = -2;
constexpr std::int32_t END_OF_INPUT = 0;
constexpr std::size_t MAXIMUM_STACK_DEPTH = 10000;

}

namespace {

struct InstructionArguments {
    char const* name = nullptr;
    std::size_t count = 0;
    bool single = false;
    std::array<std::uint8_t, 3> scalar{};
};

constexpr std::array<InstructionArguments, 12> INSTRUCTION_ARGUMENTS = {
    InstructionArguments{.name = "Mov", .count = 1, .single = true},
    InstructionArguments{.name = "Mad", .count = 3},
    InstructionArguments{.name = "Lerp", .count = 3},
    InstructionArguments{.name = "Add", .count = 2},
    InstructionArguments{.name = "Sub", .count = 2},
    InstructionArguments{.name = "Mul", .count = 2},
    InstructionArguments{.name = "Min", .count = 2},
    InstructionArguments{.name = "Max", .count = 2},
    InstructionArguments{.name = "Rsqrt", .count = 1, .single = true, .scalar = {1, 0, 0}},
    InstructionArguments{.name = "Saturate", .count = 1, .single = true},
    InstructionArguments{.name = "Dp3", .count = 2},
    InstructionArguments{.name = "Pow", .count = 2, .scalar = {1, 1, 0}},
};

}

void ShaderParser::reduce_rule(std::int32_t rule, ShaderParserValue& result, ShaderParserValue const* right, nlvm::ParserLocation const* right_locations) {
    auto const line = right_locations[0].first_line;
    auto const assign_register = [&](ShaderCoreRegisterType type, std::int32_t index) {
        result.shader_register = ShaderParserRegister{.type = type, .index = index};
    };
    switch (rule) {
    case 7:
        add_instruction(line, right[0].shader_register, static_cast<std::uint32_t>(right[1].integer),
                                      static_cast<ShaderCoreInstructionType>(right[3].integer), right[5].arguments);
        return;
    case 8: {
        auto const function = move_instruction();
        auto* arguments = create_arguments(right[3].operand);
        add_instruction(line, right[0].shader_register, static_cast<std::uint32_t>(right[1].integer), function, arguments);
        return;
    }
    case 9:
        assign_register(texture_register(line, right[0].integer), right[0].integer);
        return;
    case 10:
        assign_register(temporary_register(line, right[0].integer), right[0].integer);
        return;
    case 11:
        assign_register(entity_register(line, right[0].integer), right[0].integer);
        return;
    case 12:
        assign_register(result_register(), -1);
        return;
    case 13:
        assign_register(emission_register(), -1);
        return;
    case 14:
        assign_register(specular_register(), -1);
        return;
    case 15:
        assign_register(ambient_register(), -1);
        return;
    case 16:
        assign_register(color_register(), -1);
        return;
    case 17:
        assign_register(metallic_register(), -1);
        return;
    case 18:
        assign_register(smoothness_register(), -1);
        return;
    case 19:
        assign_register(roughness_register(), -1);
        return;
    case 20:
    case 22:
        result.integer = 0;
        return;
    case 21:
        result.integer = static_cast<std::int32_t>(parse_components(line, right[1].identifier, true));
        return;
    case 23:
        result.integer = static_cast<std::int32_t>(parse_components(line, right[1].identifier, false));
        return;
    case 24:
        result.integer = static_cast<std::int32_t>(parse_function(line, right[0].identifier));
        return;
    case 25:
        result.arguments = create_arguments(nullptr);
        return;
    case 26:
        result.arguments = right[0].arguments;
        return;
    case 27:
        result.arguments = prepend_argument(right[2].arguments, right[0].operand);
        return;
    case 28:
        result.arguments = create_arguments(right[0].operand);
        return;
    case 29:
        result.operand = create_register_operand(line, right[0].shader_register, static_cast<std::uint32_t>(right[1].integer));
        return;
    case 30:
        result.operand = create_constant_operand(line, right[0].number);
        return;
    case 31:
        result.operand = create_vector_operand(line, right[0].vector, static_cast<std::uint32_t>(right[1].integer));
        return;
    case 32:
    case 34:
        result.number = right[0].number;
        return;
    case 33:
        result.vector = {right[1].number, right[3].number, right[5].number, right[7].number};
        return;
    case 35:
        result.number = static_cast<float>(right[0].integer);
        return;
    default:
        return;
    }
}

ShaderParser::ShaderParser() {
    reset();
    tex_unit_count = 0;
    physically_based = false;
}

ShaderParser::~ShaderParser() {
    clear();
    tex_unit_count = 0;
    physically_based = false;
}

void ShaderParser::clear() {
    scanner.reset();
    core.reset();
    reset();
}

bool ShaderParser::parse(JobState* job, FilePath const& path, std::string const& text, std::int32_t texture_unit_count,
                         bool physically_based_mode) {
    clear();
    tex_unit_count = texture_unit_count;
    physically_based = physically_based_mode;
    core = std::make_unique<ShaderCore>();
    scanner = std::make_unique<ShaderScanner>();
    scanner->shader_parser = this;
    begin_input(text.c_str(), path);
    auto const grammar_result = parse_shader_grammar();
    end_input();
    if (!has_error) {
        fixup_constraints();
        if (!has_error) {
            check_semantic();
        }
    }
    if (job != nullptr) {
        report_messages(*job);
    }
    if (grammar_result != BisonResult::accepted) {
        return false;
    }
    return !has_error;
}

void ShaderParser::fixup_constraints() {
    if (!core) {
        return;
    }
    auto remaining = core->instructions.size();
    if (remaining == 0) {
        return;
    }
    while (!has_error) {
        auto& instruction = *core->instructions[remaining - 1];
        check_arguments(instruction);
        if (has_error) {
            return;
        }
        ShaderCoreOperand* first = nullptr;
        ShaderCoreOperand* second = nullptr;
        if (instruction.arguments != nullptr) {
            auto const count = instruction.arguments->size();
            for (std::size_t index = 0; index < count; ++index) {
                auto& operand = *(*instruction.arguments)[index];
                if (operand.type != ShaderCoreRegisterType::vector_constant) {
                    continue;
                }
                auto const& constant = operand.constant;
                if (operand.swizzle.is_scalar()) {
                    auto const value = constant[component_slot(operand.swizzle.components[0])];
                    operand.constant = {value, value, value, value};
                } else if (!(constant[0] == constant[1] && constant[1] == constant[2] && constant[2] == constant[3])) {
                    continue;
                }
                operand.type = ShaderCoreRegisterType::constant;
                operand.index = -1;
                operand.swizzle = ShaderCoreSwizzle{};
            }
            auto const& arguments = *instruction.arguments;
            if (!arguments.empty()) {
                first = arguments[0];
                second = arguments.size() > 1 ? arguments[1] : nullptr;
            }
        }
        --remaining;
        if (instruction.type > ShaderCoreInstructionType::power) {
            auto location = location_at(instruction.line);
            record_error(&location, "fixupConstraints: unknown instruction");
        } else if (auto const folded = folded_constant(instruction.type, first, second)) {
            first->set_constant(*folded);
            instruction.type = ShaderCoreInstructionType::move;
            auto& arguments = *instruction.arguments;
            if (arguments.size() > 1) {
                arguments.erase(arguments.begin() + 1);
            }
        }
        if (remaining == 0) {
            return;
        }
    }
}

void ShaderParser::check_semantic() {
    std::array<std::array<std::uint8_t, 4>, 4> initialized{};
    if (!core) {
        return;
    }
    auto const& instructions = core->instructions;
    if (instructions.size() > MAXIMUM_INSTRUCTION_COUNT) {
        auto location = location_at(0);
        record_error(&location, "Too many instructions");
    }
    if (instructions.empty()) {
        return;
    }
    auto uses_specular = false;
    auto uses_metallic = false;
    auto const count = instructions.size();
    for (std::size_t position = 0; position < count; ++position) {
        auto const& instruction = *core->instructions[position];
        check_arguments(instruction);
        if (has_error) {
            break;
        }
        auto const location = location_at(instruction.line);
        auto const record = [&](char const* message) { record_error(&location, message); };
        auto const argument_count = instruction.arguments->size();
        for (std::size_t index = 0; index < argument_count; ++index) {
            auto const& operand = *(*instruction.arguments)[index];
            switch (operand.type) {
            case ShaderCoreRegisterType::result:
                record("Result cannot be used as input register");
                break;
            case ShaderCoreRegisterType::emission:
                record("Emission cannot be used as input register");
                break;
            case ShaderCoreRegisterType::specular:
                uses_specular = true;
                break;
            case ShaderCoreRegisterType::metallic:
                record("Metallic cannot be used as input register");
                break;
            case ShaderCoreRegisterType::smoothness:
                record("Smoothness cannot be used as input register");
                break;
            case ShaderCoreRegisterType::roughness:
                record("Roughness cannot be used as input register");
                break;
            case ShaderCoreRegisterType::ambient:
                record("Ambient cannot be used as input register");
                break;
            case ShaderCoreRegisterType::texture:
                if (static_cast<std::uint32_t>(operand.index) >= TEXTURE_REGISTER_COUNT || operand.index >= tex_unit_count) {
                    record("Accessing undefined tex register");
                }
                break;
            case ShaderCoreRegisterType::temporary: {
                auto const temporary = static_cast<std::uint32_t>(operand.index);
                if (temporary >= TEMPORARY_REGISTER_COUNT) {
                    record("Accessing unknown tmp register");
                    break;
                }
                auto const& components = operand.swizzle.components;
                std::array<std::uint8_t, 4> const slots = {component_slot(components[0]), component_slot(components[1]),
                                                           component_slot(components[2]), component_slot(components[3])};
                auto const read = instruction.read_components();
                for (std::size_t slot = 0; slot < component_count; ++slot) {
                    auto const component = slots[slot];
                    if (!read[slot] || component >= component_count || initialized[temporary][component] != 0) {
                        continue;
                    }
                    std::array<char, MESSAGE_SIZE> message{};
                    std::snprintf(message.data(), message.size(), "Source tmp%d.%c is read but not initialized", static_cast<std::int32_t>(temporary),
                                  static_cast<int>(COMPONENT_LETTERS[component]));
                    record(message.data());
                    break;
                }
                break;
            }
            case ShaderCoreRegisterType::entity:
                if (static_cast<std::uint32_t>(operand.index) >= ENTITY_REGISTER_COUNT) {
                    record("Accessing undefined entity register");
                }
                break;
            default:
                break;
            }
        }
        switch (instruction.output_type) {
        case ShaderCoreRegisterType::constant:
        case ShaderCoreRegisterType::vector_constant:
            record("Const value cannot be used as output register");
            break;
        case ShaderCoreRegisterType::specular:
            uses_specular = true;
            break;
        case ShaderCoreRegisterType::metallic:
            uses_metallic = true;
            break;
        case ShaderCoreRegisterType::color:
            record("Color register cannot be used as output register");
            break;
        case ShaderCoreRegisterType::texture:
            record("Tex register cannot be used as output register");
            break;
        case ShaderCoreRegisterType::temporary: {
            auto const temporary = static_cast<std::uint32_t>(instruction.output_index);
            if (temporary >= TEMPORARY_REGISTER_COUNT) {
                break;
            }
            for (std::uint32_t component = 0; component < component_count; ++component) {
                if (has_flag(instruction.output_mask, COMPONENT_MASKS[component])) {
                    initialized[temporary][component] = 1;
                }
            }
            break;
        }
        case ShaderCoreRegisterType::entity:
            record("Entity register cannot be used as output register");
            break;
        default:
            break;
        }
    }
    auto location = location_at(0);
    if (physically_based && uses_specular) {
        record_error(&location, "Specular register cannot be used in PBR mode");
        return;
    }
    if (uses_specular && uses_metallic) {
        record_error(&location, "Specular and Metallic registers cannot be used within the same shader");
    }
}

void ShaderParser::check_arguments(ShaderCoreInstruction const& instruction) {
    auto const& arguments = *instruction.arguments;
    auto const type = static_cast<std::uint8_t>(instruction.type);
    auto location = location_at(instruction.line);
    if (instruction.type > ShaderCoreInstructionType::power) {
        record_error(&location, "Internal Error: unknown instruction");
        if (arguments.empty()) {
            return;
        }
        location = location_at(instruction.line);
        report_error(&location, "%s instruction requires %zu parameters", "", std::size_t{0});
        return;
    }
    auto const& expected = INSTRUCTION_ARGUMENTS[type];
    auto const count = arguments.size();
    if (count != expected.count) {
        if (expected.single) {
            report_error(&location, "%s instruction requires 1 parameter", expected.name);
            return;
        }
        report_error(&location, "%s instruction requires %zu parameters", expected.name, expected.count);
        return;
    }
    for (std::size_t index = 0; index < count; ++index) {
        if (expected.scalar[index] == 0) {
            continue;
        }
        auto const* operand = (*instruction.arguments)[index];
        if (operand->swizzle.is_scalar() || operand->type == ShaderCoreRegisterType::constant) {
            continue;
        }
        location = location_at(instruction.line);
        report_error(&location, "%s instruction requires parameter with single component swizzle (.r, .g, .b, .a) or scalar constant",
                            expected.name);
    }
}

std::unique_ptr<ShaderCore> ShaderParser::take_result(bool falls_back_to_default) {
    auto result = std::move(core);
    if (!result) {
        return result;
    }
    if (has_error && falls_back_to_default) {
        result.reset();
        result = create_default_shader_core();
    }
    return result;
}

ShaderCoreInstructionType ShaderParser::parse_function(std::int32_t line, char const* name) {
    struct NamedFunction {
        char const* name;
        ShaderCoreInstructionType function;
    };
    static constexpr std::array NAMED_FUNCTIONS = {
        NamedFunction{.name = "add", .function = ShaderCoreInstructionType::add},
        NamedFunction{.name = "sub", .function = ShaderCoreInstructionType::subtract},
        NamedFunction{.name = "mul", .function = ShaderCoreInstructionType::multiply},
        NamedFunction{.name = "min", .function = ShaderCoreInstructionType::minimum},
        NamedFunction{.name = "max", .function = ShaderCoreInstructionType::maximum},
        NamedFunction{.name = "lerp", .function = ShaderCoreInstructionType::linear_interpolation},
        NamedFunction{.name = "rsqrt", .function = ShaderCoreInstructionType::reciprocal_square_root},
        NamedFunction{.name = "saturate", .function = ShaderCoreInstructionType::saturate},
        NamedFunction{.name = "mad", .function = ShaderCoreInstructionType::multiply_add},
        NamedFunction{.name = "dp3", .function = ShaderCoreInstructionType::dot_product},
        NamedFunction{.name = "pow", .function = ShaderCoreInstructionType::power},
    };
    for (auto const& named : NAMED_FUNCTIONS) {
        if (compare_case_insensitive(name, named.name) == 0) {
            return named.function;
        }
    }
    auto location = location_at(line);
    report_error(&location, "Unknown function: %s", name);
    return ShaderCoreInstructionType::move;
}

ShaderCoreInstructionType ShaderParser::move_instruction() const {
    return ShaderCoreInstructionType::move;
}

ShaderCoreRegisterType ShaderParser::result_register() const {
    return ShaderCoreRegisterType::result;
}

ShaderCoreRegisterType ShaderParser::emission_register() const {
    return ShaderCoreRegisterType::emission;
}

ShaderCoreRegisterType ShaderParser::specular_register() const {
    return ShaderCoreRegisterType::specular;
}

ShaderCoreRegisterType ShaderParser::ambient_register() const {
    return ShaderCoreRegisterType::ambient;
}

ShaderCoreRegisterType ShaderParser::color_register() const {
    return ShaderCoreRegisterType::color;
}

ShaderCoreRegisterType ShaderParser::metallic_register() const {
    return ShaderCoreRegisterType::metallic;
}

ShaderCoreRegisterType ShaderParser::smoothness_register() const {
    return ShaderCoreRegisterType::smoothness;
}

ShaderCoreRegisterType ShaderParser::roughness_register() const {
    return ShaderCoreRegisterType::roughness;
}

ShaderCoreRegisterType ShaderParser::temporary_register(std::int32_t line, std::int32_t index) {
    if (static_cast<std::uint32_t>(index) < TEMPORARY_REGISTER_COUNT) {
        return ShaderCoreRegisterType::temporary;
    }
    auto location = location_at(line);
    record_error(&location, "Invalid tmp register index. Allowed: 0..3");
    return ShaderCoreRegisterType::none;
}

ShaderCoreRegisterType ShaderParser::texture_register(std::int32_t line, std::int32_t index) {
    if (static_cast<std::uint32_t>(index) >= TEXTURE_REGISTER_COUNT) {
        auto location = location_at(line);
        record_error(&location, "Invalid tex register index. Allowed: 0..3");
        return ShaderCoreRegisterType::none;
    }
    if (tex_unit_count > index) {
        return ShaderCoreRegisterType::texture;
    }
    auto location = location_at(line);
    report_error(&location, "Tex%d register cannot be used because no texture assigned to texture unit %d", index, index);
    return ShaderCoreRegisterType::none;
}

ShaderCoreRegisterType ShaderParser::entity_register(std::int32_t line, std::int32_t index) {
    if (static_cast<std::uint32_t>(index) < ENTITY_REGISTER_COUNT) {
        return ShaderCoreRegisterType::entity;
    }
    std::string message;
    format_text(message, "Invalid entity register index. Allowed: 0..%d", static_cast<std::int32_t>(ENTITY_REGISTER_COUNT - 1));
    auto location = location_at(line);
    record_error(&location, message);
    return ShaderCoreRegisterType::none;
}

ShaderCoreOperand* ShaderParser::create_constant_operand(std::int32_t line, float value) {
    auto* operand = core->create_operand();
    operand->type = ShaderCoreRegisterType::constant;
    operand->index = -1;
    operand->constant = {value, value, value, value};
    operand->line = line;
    return operand;
}

ShaderCoreOperand* ShaderParser::create_vector_operand(std::int32_t line, std::array<float, 4> const& values, std::uint32_t swizzle_code) {
    auto* operand = core->create_operand();
    operand->type = ShaderCoreRegisterType::vector_constant;
    operand->index = -1;
    operand->constant = values;
    decode_swizzle(line, swizzle_code, *operand);
    operand->line = line;
    return operand;
}

ShaderCoreOperand* ShaderParser::create_register_operand(std::int32_t line, ShaderParserRegister const& source, std::uint32_t swizzle_code) {
    auto* operand = core->create_operand();
    operand->type = source.type;
    operand->index = is_indexed_register(source.type) ? source.index : -1;
    decode_swizzle(line, swizzle_code, *operand);
    operand->line = line;
    return operand;
}

bool ShaderParser::decode_swizzle(std::int32_t line, std::uint32_t swizzle_code, ShaderCoreOperand& operand) {
    operand.swizzle = ShaderCoreSwizzle();
    auto const first = swizzle_code & COMPONENT_CODE_MASK;
    auto const second = (swizzle_code >> 4) & COMPONENT_CODE_MASK;
    auto const third = (swizzle_code >> 8) & COMPONENT_CODE_MASK;
    auto const fourth = (swizzle_code >> 12) & COMPONENT_CODE_MASK;
    auto const invalid = [&] {
        auto location = location_at(line);
        record_error(&location, "Invalid swizzle");
        return false;
    };
    if (first > component_count || second > component_count || third > component_count || fourth > component_count) {
        return invalid();
    }
    auto const others = second | third | fourth;
    if (first == 0) {
        if (others != 0) {
            return invalid();
        }
        operand.swizzle = ShaderCoreSwizzle();
        return true;
    }
    if (others == 0) {
        operand.swizzle = ShaderCoreSwizzle(swizzle_component(first - 1));
        return true;
    }
    if (second == 0 || third == 0 || fourth == 0) {
        return invalid();
    }
    auto const first_component = swizzle_component(first - 1);
    auto const second_component = swizzle_component(second - 1);
    auto const third_component = swizzle_component(third - 1);
    auto const fourth_component = swizzle_component(fourth - 1);
    operand.swizzle = ShaderCoreSwizzle(first_component, second_component, third_component, fourth_component);
    return true;
}

bool ShaderParser::decode_mask(std::int32_t line, std::uint32_t mask_code, ComponentMask& mask) {
    mask = ComponentMask{};
    auto const first = mask_code & COMPONENT_CODE_MASK;
    auto const second = (mask_code >> 4) & COMPONENT_CODE_MASK;
    auto const third = (mask_code >> 8) & COMPONENT_CODE_MASK;
    auto const fourth = (mask_code >> 12) & COMPONENT_CODE_MASK;
    auto const invalid = [&] {
        auto location = location_at(line);
        record_error(&location, "Invalid mask");
        return false;
    };
    if (first > component_count || second > component_count || third > component_count || fourth > component_count) {
        return invalid();
    }
    if (first != 0 && (second - 1 < first || third - 1 < first || fourth - 1 < first)) {
        return invalid();
    }
    if (second != 0 && (third - 1 < second || fourth - 1 < second)) {
        return invalid();
    }
    if (third != 0 && fourth - 1 < third) {
        return invalid();
    }
    if (((mask_code | (mask_code >> 4) | (mask_code >> 8) | (mask_code >> 12)) & COMPONENT_CODE_MASK) == 0) {
        mask = ComponentMask::all;
        return true;
    }
    for (auto const component : {first, second, third, fourth}) {
        if (component != 0) {
            mask |= COMPONENT_MASKS[component - 1];
        }
    }
    return true;
}

bool ShaderParser::is_indexed_register(ShaderCoreRegisterType type) {
    return static_cast<std::uint32_t>(static_cast<std::uint8_t>(type) - static_cast<std::uint8_t>(ShaderCoreRegisterType::texture)) < 3;
}

std::optional<std::array<float, 4>> ShaderParser::folded_constant(ShaderCoreInstructionType type, ShaderCoreOperand const* first, ShaderCoreOperand const* second) {
    std::array<float, 4> values{};
    switch (type) {
    case ShaderCoreInstructionType::reciprocal_square_root: {
        if (first == nullptr || !first->is_constant()) {
            return std::nullopt;
        }
        first->constant_values(values);
        auto const value = 1.0f / std::sqrt(values[0]);
        return std::array<float, 4>{value, value, value, value};
    }
    case ShaderCoreInstructionType::saturate: {
        if (first == nullptr || !first->is_constant()) {
            return std::nullopt;
        }
        first->constant_values(values);
        for (auto& value : values) {
            value = value > 0.0f ? std::fmin(value, 1.0f) : 0.0f;
        }
        return values;
    }
    case ShaderCoreInstructionType::power: {
        if (first == nullptr || second == nullptr || first->type != ShaderCoreRegisterType::constant ||
            second->type != ShaderCoreRegisterType::constant) {
            return std::nullopt;
        }
        std::array<float, 4> exponents{};
        first->constant_values(values);
        second->constant_values(exponents);
        if (!(exponents[0] > 0.0f) || !(values[0] > 0.0f)) {
            return std::nullopt;
        }
        auto const value = std::pow(values[0], exponents[0]);
        return std::array<float, 4>{value, value, value, value};
    }
    default:
        return std::nullopt;
    }
}

std::uint32_t ShaderParser::parse_components(std::int32_t line, char const* text, bool is_swizzle) {
    auto const component_code = [](char letter) -> std::uint32_t {
        switch (letter) {
        case 'x':
        case 'X':
        case 'r':
        case 'R':
            return 1;
        case 'y':
        case 'Y':
        case 'g':
        case 'G':
            return 2;
        case 'z':
        case 'Z':
        case 'b':
        case 'B':
            return 3;
        case 'w':
        case 'W':
        case 'a':
        case 'A':
            return 4;
        default:
            return 0;
        }
    };
    auto const length = std::strlen(text);
    auto invalid = length < 1 || length > component_count;
    std::uint32_t code = 0;
    std::uint32_t shift = 0;
    for (std::size_t index = 0; index < length; ++index) {
        auto const component = component_code(text[index]);
        if (component == 0) {
            invalid = true;
        }
        code |= component << (shift % 32);
        shift += 4;
    }
    if (invalid) {
        auto location = location_at(line);
        report_error(&location, is_swizzle ? "Invalid swizzle: %s" : "Invalid mask: %s", text);
    }
    return code;
}

std::vector<ShaderCoreOperand*>* ShaderParser::create_arguments(ShaderCoreOperand* operand) {
    auto* arguments = core->create_argument_list();
    if (operand != nullptr) {
        arguments->insert(arguments->begin(), operand);
    }
    return arguments;
}

std::vector<ShaderCoreOperand*>* ShaderParser::prepend_argument(std::vector<ShaderCoreOperand*>* arguments, ShaderCoreOperand* operand) {
    arguments->insert(arguments->begin(), operand);
    return arguments;
}

void ShaderParser::add_instruction(std::int32_t line, ShaderParserRegister const& output, std::uint32_t mask_code, ShaderCoreInstructionType function,
                                   std::vector<ShaderCoreOperand*>* arguments) {
    ComponentMask mask{};
    if (!decode_mask(line, mask_code, mask)) {
        return;
    }
    core->add_instruction({
        .arguments = arguments,
        .line = line,
        .output_mask = mask,
        .output_index = is_indexed_register(output.type) ? output.index : -1,
        .output_type = output.type,
        .type = function,
    });
}

BisonResult ShaderParser::parse_shader_grammar() {
    auto const& tables = shader_grammar_tables();
    std :: size_t depth = 200;
    std::vector<std::int8_t> states(depth);
    std::vector<ShaderParserValue> values(depth);
    std::vector<nlvm::ParserLocation> locations(depth);
    ShaderParserValue token_value{};
    nlvm::ParserLocation token_location = {.first_line = 1, .first_column = 1, .last_line = 1, .last_column = 1};
    locations[0] = token_location;
    std::size_t top = 0;
    std::int32_t state = 0;
    std::int32_t token = EMPTY_TOKEN;
    for (;;) {
        states[top] = static_cast<std::int8_t>(state);
        if (top >= depth - 1) {
            if (depth >= MAXIMUM_STACK_DEPTH) {
                report_shader_grammar_error(&token_location, "memory exhausted");
                return BisonResult::exhausted;
            }
            depth = std::min(depth * 2, MAXIMUM_STACK_DEPTH);
            states.resize(depth);
            values.resize(depth);
            locations.resize(depth);
            if (depth <= top + 1) {
                return BisonResult::aborted;
            }
        }
        if (state == final_state) {
            return BisonResult::accepted;
        }
        std::optional<std::int32_t> table_rule;
        auto const action = std::int32_t{tables.actions[state]};
        if (action != default_action) {
            if (token == EMPTY_TOKEN) {
                token = scanner->scan();
                token_value = scanner->value;
                token_location = scanner->location;
            }
            auto symbol = END_OF_INPUT;
            if (token <= END_OF_INPUT) {
                token = END_OF_INPUT;
            } else if (token == 256) {
                return BisonResult::aborted;
            } else {
                symbol = token <= MAXIMUM_TOKEN ? tables.translations[token] : 2;
            }
            auto const index = action + symbol;
            if (index >= 0 && index <= LAST_TABLE_INDEX && tables.checks[index] == symbol) {
                auto const entry = std::int32_t{tables.entries[index]};
                if (entry > 0) {
                    state = entry;
                    ++top;
                    values[top] = token_value;
                    locations[top] = token_location;
                    token = EMPTY_TOKEN;
                    continue;
                }
                table_rule = -entry;
            }
        }
        auto const rule = table_rule ? *table_rule : std::int32_t{tables.default_rules[state]};
        if (!table_rule && rule == 0) {
            report_shader_grammar_error(&token_location, "syntax error");
            return BisonResult::aborted;
        }
        auto const length = static_cast<std::size_t>(tables.rule_lengths[rule]);
        auto result = values[top + 1 - length];
        auto const result_location = engine::nlvm::reduced_location(locations, top, length);
        reduce_rule(rule, result, &values[top + 1 - length], &locations[top + 1 - length]);
        auto const base = top - length;
        values[base + 1] = result;
        locations[base + 1] = result_location;
        auto const symbol = tables.rule_symbols[rule] - TOKEN_SYMBOL_COUNT;
        auto const exposed = std::int32_t{states[base]};
        auto const goto_index = tables.goto_offsets[symbol] + exposed;
        state = goto_index >= 0 && goto_index <= LAST_TABLE_INDEX && tables.checks[goto_index] == exposed ? tables.entries[goto_index]
                                                                                                          : tables.default_gotos[symbol];
        top = base + 1;
    }
}

void ShaderParser::report_shader_grammar_error(nlvm::ParserLocation const* location, char const* message) {
    auto error_location = location_at(location->first_line);
    record_error(&error_location, message);
}
}
