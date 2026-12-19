#include "engine/pixel_processor.hpp"

#include "engine/file_path.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace engine::pixelprocessor {
namespace {
constexpr std::uint32_t CACHED_CHANNEL_COUNT = 4;
}

void Program::run(ProgramState& state, std::uint64_t pixel_index, PixelSampler const& sampler) const {
    state.output = {};
    auto& stack = state.stack;
    auto const stack_depth = stack_size;
    stack.resize(stack_depth);
    std::array<std::uint8_t, CACHED_CHANNEL_COUNT> cached{};
    std::array<Vector4<float>, CACHED_CHANNEL_COUNT> cache{};
    auto const* instruction = instructions.data();
    if (instructions.empty()) {
        return;
    }
    auto* stack_top = stack.data();
    for (;;) {
        auto const* const opcode_address = instruction;
        auto const opcode = static_cast<Instruction>(*instruction++);
        switch (opcode) {
        case Instruction::push_constant: {
            float constant;
            std::memcpy(&constant, opcode_address + 1, sizeof(constant));
            instruction = opcode_address + 5;
            *stack_top = {constant, 0.0f, 0.0f, 0.0f};
            ++stack_top;
            break;
        }
        case Instruction::push_channel: {
            std::uint32_t channel;
            std::memcpy(&channel, opcode_address + 1, sizeof(channel));
            instruction = opcode_address + 5;
            Vector4<float> value;
            if (channel <= 3) {
                if (cached[channel] == 0) {
                    cached[channel] = 1;
                    cache[channel] = sampler(channel, pixel_index);
                }
                value = cache[channel];
            } else {
                value = sampler(channel, pixel_index);
            }
            *stack_top = {value.x, value.y, value.z, value.w};
            ++stack_top;
            break;
        }
        case Instruction::push_output:
            *stack_top = state.output;
            ++stack_top;
            break;
        case Instruction::store_output: {
            auto const mask = opcode_address[1];
            auto const& popped = stack_top[-1];
            std::size_t read_index = 0;
            for (std::size_t component = 0; component < 4; ++component) {
                if ((mask >> component & 1) != 0) {
                    state.output[component] = popped[read_index++];
                }
            }
            instruction = opcode_address + 2;
            --stack_top;
            break;
        }
        case Instruction::swizzle_copy: {
            auto const copy = stack_top[-1];
            std::size_t const count = opcode_address[1];
            std::uint32_t selectors = opcode_address[2];
            auto& destination = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                destination[index] = copy[selectors & 3];
                selectors = selectors >> 2 & 0x3f;
            }
            instruction = opcode_address + 3;
            break;
        }
        case Instruction::swizzle_in_place: {
            std::size_t const count = opcode_address[1];
            std::uint32_t selectors = opcode_address[2];
            auto& base = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                base[index] = base[selectors & 3];
                selectors = selectors >> 2 & 0x3f;
            }
            instruction = opcode_address + 3;
            break;
        }
        case Instruction::copy_first_to_second:
            stack_top[-1][1] = stack_top[-1][0];
            break;
        case Instruction::combine_two:
            stack_top[-2][1] = stack_top[-1][0];
            --stack_top;
            break;
        case Instruction::spread_first:
            stack_top[-1][1] = stack_top[-1][0];
            stack_top[-1][2] = stack_top[-1][0];
            break;
        case Instruction::combine_three:
            stack_top[-3][1] = stack_top[-2][0];
            stack_top[-3][2] = stack_top[-1][0];
            stack_top -= 2;
            break;
        case Instruction::spread_first_to_all:
            stack_top[-1][1] = stack_top[-1][0];
            stack_top[-1][2] = stack_top[-1][0];
            stack_top[-1][3] = stack_top[-1][0];
            break;
        case Instruction::combine_four:
            stack_top[-4][1] = stack_top[-3][0];
            stack_top[-4][2] = stack_top[-2][0];
            stack_top[-4][3] = stack_top[-1][0];
            stack_top -= 3;
            break;
        case Instruction::add: {
            std::size_t const count = opcode_address[1];
            auto& first = stack_top[-2];
            auto const& second = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                first[index] = second[index] + first[index];
            }
            instruction = opcode_address + 2;
            --stack_top;
            break;
        }
        case Instruction::subtract: {
            std::size_t const count = opcode_address[1];
            auto& first = stack_top[-2];
            auto const& second = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                first[index] = first[index] - second[index];
            }
            instruction = opcode_address + 2;
            --stack_top;
            break;
        }
        case Instruction::multiply: {
            std::size_t const count = opcode_address[1];
            auto& first = stack_top[-2];
            auto const& second = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                first[index] = second[index] * first[index];
            }
            instruction = opcode_address + 2;
            --stack_top;
            break;
        }
        case Instruction::divide: {
            std::size_t const count = opcode_address[1];
            auto& first = stack_top[-2];
            auto const& second = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                first[index] = first[index] / second[index];
            }
            instruction = opcode_address + 2;
            --stack_top;
            break;
        }
        case Instruction::negate: {
            std::size_t const count = opcode_address[1];
            auto& top = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                top[index] = -top[index];
            }
            instruction = opcode_address + 2;
            break;
        }
        case Instruction::saturate: {
            std::size_t const count = opcode_address[1];
            auto& top = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                auto const value = top[index];
                top[index] = value > 0.0f ? std::fmin(value, 1.0f) : 0.0f;
            }
            instruction = opcode_address + 2;
            break;
        }
        case Instruction::saturate_scalar: {
            auto const value = stack_top[-1][0];
            stack_top[-1][0] = value > 0.0f ? std::fmin(value, 1.0f) : 0.0f;
            break;
        }
        case Instruction::square: {
            std::size_t const count = opcode_address[1];
            auto& top = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                top[index] = top[index] * top[index];
            }
            instruction = opcode_address + 2;
            break;
        }
        case Instruction::square_root: {
            std::size_t const count = opcode_address[1];
            auto& top = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                top[index] = std::sqrt(top[index]);
            }
            instruction = opcode_address + 2;
            break;
        }
        case Instruction::minimum: {
            std::size_t const count = opcode_address[1];
            auto& first = stack_top[-2];
            auto const& second = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                first[index] = second[index] < first[index] ? second[index] : first[index];
            }
            instruction = opcode_address + 2;
            --stack_top;
            break;
        }
        case Instruction::maximum: {
            std::size_t const count = opcode_address[1];
            auto& first = stack_top[-2];
            auto const& second = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                first[index] = first[index] < second[index] ? second[index] : first[index];
            }
            instruction = opcode_address + 2;
            --stack_top;
            break;
        }
        case Instruction::power: {
            auto const exponents = stack_top[-1];
            std::size_t const count = opcode_address[1];
            auto& bases = stack_top[-2];
            for (std::size_t index = 0; index < count; ++index) {
                bases[index] = std::pow(bases[index], exponents[index]);
            }
            instruction = opcode_address + 2;
            --stack_top;
            break;
        }
        case Instruction::power_scalar:
            --stack_top;
            stack_top[-1][0] = std::pow(stack_top[-1][0], stack_top[0][0]);
            break;
        case Instruction::linear_interpolate: {
            std::size_t const count = opcode_address[1];
            auto& first = stack_top[-3];
            auto const& second = stack_top[-2];
            auto const& amount = stack_top[-1];
            for (std::size_t index = 0; index < count; ++index) {
                first[index] = first[index] * (1.0f - amount[index]) + amount[index] * second[index];
            }
            instruction = opcode_address + 2;
            stack_top -= 2;
            break;
        }
        case Instruction::end:
            return;
        default:
            std::abort();
        }
    }
}

void Program::emit_instruction_byte(std::uint8_t value) {
    instructions.push_back(value);
}

void Program::emit_spread(std::int32_t count) {
    switch (count & 7) {
    case 4:
        emit_instruction_byte(static_cast<std::uint8_t>(Instruction::spread_first_to_all));
        break;
    case 3:
        emit_instruction_byte(static_cast<std::uint8_t>(Instruction::spread_first));
        break;
    case 2:
        emit_instruction_byte(static_cast<std::uint8_t>(Instruction::copy_first_to_second));
        break;
    default:
        break;
    }
}
}
