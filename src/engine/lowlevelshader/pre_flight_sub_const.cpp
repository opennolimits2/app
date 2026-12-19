#include "engine/lowlevelshader/pre_flight_sub_const.hpp"

#include "engine/allege.hpp"
#include "engine/lowlevelshader/constant_vector.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::lowlevelshader {
bool PreFlightSubConst::add(parser::ConstantVector const& constant) {
    if (constant.scalar) {
        auto const value = constant.values[0];
        auto const existing = count;
        if (existing >= 1) {
            for (std::int32_t index = 0; index < existing; ++index) {
                if (values[static_cast<std::size_t>(index)] == value) {
                    return true;
                }
            }
            if (existing > 3) {
                return false;
            }
        }
        count = existing + 1;
        values[static_cast<std::size_t>(existing)] = value;
        return true;
    }
    auto const existing = count;
    if (existing >= 4) {
        return values[0] == constant.values[0] && values[1] == constant.values[1] && values[2] == constant.values[2] &&
               values[3] == constant.values[3];
    }
    for (std::int32_t index = 0; index < existing; ++index) {
        auto const value = values[static_cast<std::size_t>(index)];
        if (!(value == constant.values[0] || value == constant.values[1] || value == constant.values[2] || value == constant.values[3])) {
            return false;
        }
    }
    values = constant.values;
    count = 4;
    return true;
}
}
