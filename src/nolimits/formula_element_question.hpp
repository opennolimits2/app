#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
struct XMLTagElement;
}

namespace nolimits {
enum class FormulaUnitType {
    none = 0,
    length = 1,
    speed = 2,
    custom_text = 3,
};

struct FormulaElementQuestion {
    std::string name;
    std::string brief_description;
    std::string detailed_description;
    std::string unit_text;
    FormulaUnitType unit_type;
    double minimum;
    double maximum;
    double default_value;
    double value;
    bool allow_zero;
    bool allow_decimal;

    bool read(engine::XMLTagElement* tag);
};
}
