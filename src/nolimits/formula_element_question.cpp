#include "nolimits/formula_element_question.hpp"

#include "engine/embedded_bitmap.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/formula_element.hpp"

#include <cstdint>

namespace nolimits {
bool FormulaElementQuestion::read(engine::XMLTagElement* tag) {
    std::int32_t unit_mode = 0;
    bool decimal_allowed = true;
    bool zero_allowed = true;
    if (!tag->get_tag_text("name", name) || !tag->get_tag_text("briefdescription", brief_description) ||
        !tag->get_tag_text("detaileddescription", detailed_description) || !tag->get_tag_text("customunit", unit_text) ||
        !tag->get_tag_bool("allowdecimal", decimal_allowed) || !tag->get_tag_bool("allowzero", zero_allowed) ||
        !tag->get_tag_int32("unitmode", unit_mode) || !tag->get_tag_double("minvalue", minimum) || !tag->get_tag_double("maxvalue", maximum) ||
        !tag->get_tag_double("defaultvalue", default_value)) {
        return false;
    }
    allow_decimal = decimal_allowed;
    allow_zero = zero_allowed;
    auto const known_unit = static_cast<std::uint32_t>(unit_mode) <= static_cast<std::uint32_t>(FormulaUnitType::custom_text);
    unit_type = known_unit ? static_cast<FormulaUnitType>(unit_mode) : FormulaUnitType::none;
    return true;
}
}
