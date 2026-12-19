#include "engine/shader_core.hpp"

#include "engine/allege.hpp"

#include <array>
#include <cstdint>

namespace engine {
namespace {
constexpr std::array<ComponentMask, 5> RELEVANT_OUTPUT_MASKS = {ComponentMask::xyz, ComponentMask::x, ComponentMask::x, ComponentMask::x, ComponentMask::x};
}

bool ShaderCoreInstruction::modifies_color() const {
    if (type != ShaderCoreInstructionType::saturate && type != ShaderCoreInstructionType::move) {
        return true;
    }
    if (arguments == nullptr || arguments->empty()) {
        return false;
    }
    return !arguments->front()->swizzle.is_identity();
}

bool ShaderCoreInstruction::writes_result_alpha() const {
    return output_index == -1 && output_type == ShaderCoreRegisterType::result &&
           has_flag(output_mask, ComponentMask::w);
}

std::array<bool, 4> ShaderCoreInstruction::read_components() const {
    if (type > ShaderCoreInstructionType::power) {
        Tools::intern_error("checkSemantic: Unknown instruction");
    }
    switch (type) {
    case ShaderCoreInstructionType::move:
    case ShaderCoreInstructionType::multiply_add:
    case ShaderCoreInstructionType::linear_interpolation:
    case ShaderCoreInstructionType::add:
    case ShaderCoreInstructionType::subtract:
    case ShaderCoreInstructionType::multiply:
    case ShaderCoreInstructionType::minimum:
    case ShaderCoreInstructionType::maximum:
    case ShaderCoreInstructionType::saturate: {
        auto const mask = output_mask;
        return {has_flag(mask, ComponentMask::x), has_flag(mask, ComponentMask::y), has_flag(mask, ComponentMask::z), has_flag(mask, ComponentMask::w)};
    }
    case ShaderCoreInstructionType::reciprocal_square_root:
    case ShaderCoreInstructionType::power:
        return {true, false, false, false};
    default:
        return {true, true, true, false};
    }
}

bool ShaderCoreInstruction::writes_used_output() const {
    auto const slot = static_cast<std::uint32_t>(output_type) - static_cast<std::uint32_t>(ShaderCoreRegisterType::specular);
    if (slot < RELEVANT_OUTPUT_MASKS.size()) {
        return has_flag(output_mask, RELEVANT_OUTPUT_MASKS[slot]);
    }
    return true;
}
}
