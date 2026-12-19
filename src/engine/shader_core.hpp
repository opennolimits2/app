#pragma once

#include "engine/flags.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

enum class ComponentMask : std::uint32_t {
    x = 0x1,
    y = 0x2,
    z = 0x4,
    w = 0x8,
    xyz = 0x7,
    all = 0xf,
};
}

template <>
inline constexpr bool is_flag_enum<engine::ComponentMask> = true;

namespace engine {

inline constexpr std::array<ComponentMask, 4> COMPONENT_MASKS = {ComponentMask::x, ComponentMask::y, ComponentMask::z, ComponentMask::w};

enum class ShaderCoreRegisterType : std::uint8_t {
    none = 0,
    constant = 1,
    vector_constant = 2,
    result = 3,
    emission = 4,
    specular = 5,
    metallic = 6,
    smoothness = 7,
    roughness = 8,
    ambient = 9,
    color = 10,
    texture = 11,
    temporary = 12,
    entity = 13,
};

enum class ShaderCoreInstructionType : std::uint8_t {
    move,
    multiply_add,
    linear_interpolation,
    add,
    subtract,
    multiply,
    minimum,
    maximum,
    reciprocal_square_root,
    saturate,
    dot_product,
    power,
};

struct ShaderCoreSetup {
    std::string color_input_register;
    std::string met_smooth_roughness_out_register;
};

enum class ShaderComponent : std::uint8_t {
    x = 0,
    y = 1,
    z = 2,
    w = 3,
};

struct ShaderCoreSwizzle {
    std::array<ShaderComponent, 4> components{ShaderComponent::x, ShaderComponent::y, ShaderComponent::z, ShaderComponent::w};

    ShaderCoreSwizzle() = default;
    explicit ShaderCoreSwizzle(ShaderComponent component);
    ShaderCoreSwizzle(ShaderComponent first, ShaderComponent second, ShaderComponent third, ShaderComponent fourth);
    bool is_scalar() const;
    bool is_alpha_broadcast() const;
    bool is_identity() const;
};

ShaderComponent swizzle_component(std::uint32_t index);
std::uint8_t component_slot(ShaderComponent component);

struct ShaderCoreOperand {
    std::int32_t index = -1;
    ShaderCoreRegisterType type = ShaderCoreRegisterType::none;
    ShaderCoreSwizzle swizzle;
    std::array<float, 4> constant{};
    std::int32_t line = 0;

    void write(ShaderCoreSetup const& setup, std::string& code) const;
    void set_constant(std::array<float, 4> const& values);
    void constant_values(std::array<float, 4>& values) const;
    bool is_constant() const;
};

struct ShaderCoreInstruction {
    std::vector<ShaderCoreOperand*>* arguments = nullptr;
    std::int32_t line = 0;
    ComponentMask output_mask{};
    std::int32_t output_index = 0;
    ShaderCoreRegisterType output_type = ShaderCoreRegisterType::none;
    ShaderCoreInstructionType type = ShaderCoreInstructionType::move;

    bool writes_used_output() const;
    void write_output(ShaderCoreSetup const& setup, std::string& code) const;
    bool modifies_color() const;
    bool writes_result_alpha() const;
    std::array<bool, 4> read_components() const;
};

struct ShaderCore {
    std::vector<std::unique_ptr<std::vector<ShaderCoreOperand*>>> argument_lists;
    std::vector<std::unique_ptr<ShaderCoreOperand>> operands;
    std::vector<std::unique_ptr<ShaderCoreInstruction>> instructions;
    std::int32_t alpha_texture_unit = -1;
    bool alpha_texture_modulated = false;
    std::array<std::uint8_t, 4> used_temporaries{};
    std::array<std::uint8_t, 16> used_entity_colors{};
    bool uses_color = false;
    bool writes_emission = false;
    bool writes_specular = false;
    bool writes_ambient = false;
    bool writes_metallic = false;
    bool writes_smoothness = false;
    bool writes_roughness = false;
    std::array<bool, 4> written_result_components{};
    bool modifies_color = false;
    bool linear = false;

    ShaderCoreOperand* create_operand();
    std::vector<ShaderCoreOperand*>* create_argument_list();
    void add_instruction(ShaderCoreInstruction const& instruction);
    void analyse_registers(bool finds_alpha_texture);
    void find_alpha_texture();
    void note_output(ShaderCoreInstruction const& instruction);
    void note_inputs(std::vector<ShaderCoreOperand*> const& arguments);
};

std::unique_ptr<ShaderCore> create_default_shader_core();

}
