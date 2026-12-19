#include "nolimits/support_template_parameter.hpp"

#include "engine/job_state.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/park.hpp"
#include "nolimits/support_template_or_prefab.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
namespace {
bool default_in_range(SupportTemplateParameter const& parameter) {
    auto const value = parameter.default_value;
    if (value < parameter.minimum) {
        return false;
    }
    return !(value > parameter.maximum);
}
}

bool SupportTemplateParameter::is_valid(engine::JobState& job_state) const {
    if (type == SupportParameterType::enumeration) {
        if (!(minimum == 0.0)) {
            job_state.add_error_formatted("Invalid min/max parameter values in prefab.");
            return false;
        }
        auto const last_index = static_cast<double>(static_cast<std::uint64_t>(enum_values.size()) - 1);
        if (!(maximum == last_index) || maximum < minimum) {
            job_state.add_error_formatted("Invalid min/max parameter values in prefab.");
            return false;
        }
    } else if (maximum < minimum) {
        job_state.add_error_formatted("Invalid min/max parameter values in prefab.");
        return false;
    }
    if (type == SupportParameterType::enumeration || type == SupportParameterType::floating || type == SupportParameterType::integer) {
        if (!default_in_range(*this)) {
            job_state.add_error_formatted("Default parameter value out of range in prefab.");
            return false;
        }
        return true;
    }
    if (type == SupportParameterType::boolean) {
        auto const value = default_value;
        if (!(value == 0.0) && value != 1.0) {
            job_state.add_error_formatted("Default parameter value out of range in prefab.");
            return false;
        }
    }
    return true;
}

bool SupportTemplateParameter::parse_enum_values(engine::JobState& job_state, engine::XMLTagElement& parameter_tag, std::string& text,
                                                 engine::XMLTagIterator& enum_tags, bool valid) {
    type = SupportParameterType::enumeration;
    minimum = 0;
    maximum = 0;
    default_value = 0;
    enum_tags = parameter_tag.tag_elements("enum");
    std::int32_t next_value = 0;
    while (auto* const enum_tag = enum_tags.next()) {
        text.clear();
        if (!enum_tag->get_text(text)) {
            job_state.add_error_formatted("Empty parameter enum in prefab.");
            valid = false;
            continue;
        }
        std::int32_t attribute_value;
        auto const found = enum_tag->get_int32_attribute("value", attribute_value);
        auto const value = found ? attribute_value : next_value;
        auto& entry = enum_values.emplace_back();
        entry.text = text;
        entry.value = value;
        next_value = value + 1;
    }
    if (!valid) {
        return false;
    }
    if (enum_values.empty()) {
        job_state.add_error_formatted("No parameter enums in prefab.");
        return false;
    }
    maximum = static_cast<double>(static_cast<std::uint64_t>(enum_values.size()) - 1);
    return true;
}

bool SupportTemplateParameter::parse_type(engine::JobState& job_state, engine::XMLTagElement& parameter_tag, std::string& text,
                                          engine::XMLTagIterator& enum_tags, bool valid) {
    auto type_tags = parameter_tag.tag_elements("type");
    auto* const type_tag = type_tags.next();
    if (type_tag == nullptr) {
        job_state.add_error_formatted("No parameter type in prefab.");
        return false;
    }
    text.clear();
    if (!type_tag->get_text(text)) {
        job_state.add_error_formatted("Empty parameter type in prefab.");
        return false;
    }
    if (text == "int") {
        type = SupportParameterType::integer;
        default_value = 0.0;
        minimum = -2147483648.0;
        maximum = 2147483647.0;
        return valid;
    }
    if (text == "bool") {
        type = SupportParameterType::boolean;
        default_value = 0;
        minimum = 0;
        maximum = 1.0;
        return valid;
    }
    if (text == "double") {
        type = SupportParameterType::floating;
        default_value = 0.0;
        minimum = -1.7976931348623157e+308;
        maximum = 1.7976931348623157e+308;
        return valid;
    }
    if (text == "enum") {
        return parse_enum_values(job_state, parameter_tag, text, enum_tags, valid);
    }
    job_state.add_error_formatted("Unknown parameter type in prefab.");
    return false;
}
}
