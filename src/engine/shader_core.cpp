#include "engine/shader_core.hpp"

#include "engine/allege.hpp"
#include "engine/text_format.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
namespace {
constexpr std::uint32_t ENTITY_REGISTER_COUNT = 16;
constexpr std::array<char, 4> COMPONENT_NAMES = {'x', 'y', 'z', 'w'};

}

namespace {

void append_formatted(std::string& code, char const* format, std::int32_t value) {
    std::string text;
    format_text(text, format, value);
    code.append(text.data(), text.size());
}

}

void ShaderCore::note_output(ShaderCoreInstruction const& instruction) {
    switch (instruction.output_type) {
    case ShaderCoreRegisterType::result:
        if (has_flag(instruction.output_mask, ComponentMask::x)) {
            written_result_components[0] = true;
        }
        if (has_flag(instruction.output_mask, ComponentMask::y)) {
            written_result_components[1] = true;
        }
        if (has_flag(instruction.output_mask, ComponentMask::z)) {
            written_result_components[2] = true;
        }
        if (has_flag(instruction.output_mask, ComponentMask::w)) {
            written_result_components[3] = true;
        }
        return;
    case ShaderCoreRegisterType::emission:
        writes_emission = true;
        return;
    case ShaderCoreRegisterType::specular:
        writes_specular = true;
        return;
    case ShaderCoreRegisterType::metallic:
        writes_metallic = true;
        return;
    case ShaderCoreRegisterType::smoothness:
        writes_smoothness = true;
        return;
    case ShaderCoreRegisterType::roughness:
        writes_roughness = true;
        return;
    case ShaderCoreRegisterType::ambient:
        writes_ambient = true;
        return;
    case ShaderCoreRegisterType::temporary: {
        auto const index = static_cast<std::uint32_t>(instruction.output_index);
        ASSERT((index & ~std::uint32_t{0x3}) == 0);
        used_temporaries[index] = 1;
        return;
    }
    default:
        return;
    }
}

void ShaderCore::note_inputs(std::vector<ShaderCoreOperand*> const& arguments) {
    for (auto const* operand : arguments) {
        if (operand->type == ShaderCoreRegisterType::entity) {
            auto const index = static_cast<std::uint32_t>(operand->index);
            if (index < ENTITY_REGISTER_COUNT) {
                used_entity_colors[index] = 1;
            }
        } else if (operand->type == ShaderCoreRegisterType::color && !operand->swizzle.is_alpha_broadcast()) {
            uses_color = true;
        }
    }
}

void ShaderCore::find_alpha_texture() {
    for (auto position = instructions.size(); position != 0; --position) {
        auto const& instruction = *instructions[position - 1];
        if (!instruction.writes_result_alpha()) {
            continue;
        }
        if (instruction.arguments == nullptr) {
            return;
        }
        auto const& arguments = *instruction.arguments;
        ShaderCoreOperand const* texture = nullptr;
        bool modulated = false;
        if (instruction.type == ShaderCoreInstructionType::multiply) {
            if (arguments.size() != 2) {
                return;
            }
            auto const* first = arguments[0];
            auto const* second = arguments[1];
            if (first->type == ShaderCoreRegisterType::texture) {
                if (second->type != ShaderCoreRegisterType::color || first->swizzle.components[3] != ShaderComponent::w ||
                    second->swizzle.components[3] != ShaderComponent::w) {
                    return;
                }
                texture = first;
            } else {
                if (first->type != ShaderCoreRegisterType::color || second->type != ShaderCoreRegisterType::texture ||
                    first->swizzle.components[3] != ShaderComponent::w || second->swizzle.components[3] != ShaderComponent::w) {
                    return;
                }
                texture = second;
            }
            modulated = true;
        } else if (instruction.type == ShaderCoreInstructionType::move) {
            if (arguments.size() != 1) {
                return;
            }
            texture = arguments[0];
            if (texture->type != ShaderCoreRegisterType::texture || texture->swizzle.components[3] != ShaderComponent::w) {
                return;
            }
        } else {
            return;
        }
        if (texture->index == -1) {
            return;
        }
        alpha_texture_unit = texture->index;
        alpha_texture_modulated = modulated;
        return;
    }
}

ShaderCoreOperand* ShaderCore::create_operand() {
    return operands.emplace_back(std::make_unique<ShaderCoreOperand>()).get();
}

std::vector<ShaderCoreOperand*>* ShaderCore::create_argument_list() {
    return argument_lists.emplace_back(std::make_unique<std::vector<ShaderCoreOperand*>>()).get();
}

void ShaderCore::add_instruction(ShaderCoreInstruction const& instruction) {
    instructions.push_back(std::make_unique<ShaderCoreInstruction>(instruction));
}

void ShaderCore::analyse_registers(bool finds_alpha_texture) {
    used_temporaries = {};
    used_entity_colors = {};
    uses_color = false;
    writes_emission = false;
    writes_specular = false;
    writes_ambient = false;
    writes_metallic = false;
    writes_smoothness = false;
    writes_roughness = false;
    written_result_components = {};
    modifies_color = false;
    alpha_texture_unit = -1;
    alpha_texture_modulated = false;
    for (auto const& instruction : instructions) {
        note_output(*instruction);
        if (instruction->arguments != nullptr) {
            note_inputs(*instruction->arguments);
        }
        if (instruction->modifies_color()) {
            modifies_color = true;
        }
    }
    if (finds_alpha_texture && written_result_components[3] && !instructions.empty()) {
        find_alpha_texture();
    }
}

void ShaderCoreOperand::write(ShaderCoreSetup const& setup, std::string& code) const {
    switch (type) {
    case ShaderCoreRegisterType::constant: {
        std::string text;
        format_text(text, "%g", static_cast<double>(constant[0]));
        code.append(text.data(), text.size());
        break;
    }
    case ShaderCoreRegisterType::vector_constant: {
        std::string text;
        format_text(text, "{%g, %g, %g, %g}", static_cast<double>(constant[0]), static_cast<double>(constant[1]), static_cast<double>(constant[2]),
                    static_cast<double>(constant[3]));
        code.append(text.data(), text.size());
        break;
    }
    case ShaderCoreRegisterType::specular:
        code.append("tWorkflow");
        break;
    case ShaderCoreRegisterType::color:
        ASSERT(!setup.color_input_register.empty());
        code.append(setup.color_input_register.data(), setup.color_input_register.size());
        break;
    case ShaderCoreRegisterType::texture:
        append_formatted(code, "tTex%d", index);
        break;
    case ShaderCoreRegisterType::temporary:
        append_formatted(code, "tUserTemp%d", index);
        break;
    case ShaderCoreRegisterType::entity:
        append_formatted(code, "pEntityColor%d", index);
        break;
    default:
        Tools::intern_error("unknown reg");
    }
    if (swizzle.is_identity()) {
        return;
    }
    code.push_back('.');
    auto const& components = swizzle.components;
    auto count = std::size_t{4};
    if (components[1] == components[0] && components[2] == components[1] && components[3] == components[1]) {
        count = 1;
    }
    for (std::size_t component = 0; component < count; ++component) {
        auto const selected = static_cast<std::size_t>(components[component]);
        if (selected >= COMPONENT_NAMES.size()) {
            Tools::intern_error("unknown swizzle");
        }
        code.push_back(COMPONENT_NAMES[selected]);
    }
}

void ShaderCoreInstruction::write_output(ShaderCoreSetup const& setup, std::string& code) const {
    ComponentMask mask{};
    switch (output_type) {
    case ShaderCoreRegisterType::result:
        code.append("tPrev");
        mask = output_mask;
        break;
    case ShaderCoreRegisterType::emission:
        code.append("tEmission");
        mask = output_mask;
        break;
    case ShaderCoreRegisterType::specular:
        ASSERT(has_flag(output_mask, ComponentMask::xyz));
        code.append("tWorkflow");
        mask = output_mask & ComponentMask::xyz;
        break;
    case ShaderCoreRegisterType::metallic:
        ASSERT(has_flag(output_mask, ComponentMask::x));
        ASSERT(!setup.met_smooth_roughness_out_register.empty());
        code.append(setup.met_smooth_roughness_out_register.data(), setup.met_smooth_roughness_out_register.size());
        mask = ComponentMask::x;
        code.push_back('.');
        break;
    case ShaderCoreRegisterType::smoothness:
    case ShaderCoreRegisterType::roughness:
        ASSERT(has_flag(output_mask, ComponentMask::x));
        ASSERT(!setup.met_smooth_roughness_out_register.empty());
        code.append(setup.met_smooth_roughness_out_register.data(), setup.met_smooth_roughness_out_register.size());
        mask = ComponentMask::x;
        code.push_back('.');
        break;
    case ShaderCoreRegisterType::ambient:
        ASSERT(has_flag(output_mask, ComponentMask::x));
        code.append("tAmbMetSpecexp");
        mask = ComponentMask::x;
        code.push_back('.');
        break;
    case ShaderCoreRegisterType::temporary:
        append_formatted(code, "tUserTemp%d", output_index);
        mask = output_mask;
        break;
    default:
        Tools::intern_error("invalid out reg");
    }
    auto const separated = output_type == ShaderCoreRegisterType::metallic || output_type == ShaderCoreRegisterType::smoothness ||
                           output_type == ShaderCoreRegisterType::roughness || output_type == ShaderCoreRegisterType::ambient;
    if (separated || mask != ComponentMask::all) {
        if (!separated) {
            code.push_back('.');
        }
        for (std::size_t component = 0; component < COMPONENT_NAMES.size(); ++component) {
            if (has_flag(mask, COMPONENT_MASKS[component])) {
                code.push_back(COMPONENT_NAMES[component]);
            }
        }
    }
    code.push_back('=');
}

std::unique_ptr<ShaderCore> create_default_shader_core() {
    auto core = std::make_unique<ShaderCore>();
    auto* operand = core->create_operand();
    operand->type = ShaderCoreRegisterType::color;
    operand->index = -1;
    auto* arguments = core->create_argument_list();
    arguments->insert(arguments->begin(), operand);
    core->add_instruction({
        .arguments = arguments,
        .line = 0,
        .output_mask = ComponentMask::all,
        .output_index = -1,
        .output_type = ShaderCoreRegisterType::result,
        .type = ShaderCoreInstructionType::move,
    });
    return core;
}

ShaderComponent swizzle_component(std::uint32_t index) {
    if (index < COMPONENT_NAMES.size()) {
        return static_cast<ShaderComponent>(index);
    }
    return ShaderComponent::x;
}

std::uint8_t component_slot(ShaderComponent component) {
    auto const slot = static_cast<std::uint8_t>(component);
    if (static_cast<std::uint32_t>(slot - 1) < 3) {
        return slot;
    }
    return 0;
}

}
