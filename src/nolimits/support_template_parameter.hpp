#pragma once

#include "engine/file_path.hpp"
#include "nolimits/support_template_or_prefab.hpp"

#include <string>
#include <vector>

namespace engine {
struct JobState;
struct XMLTagElement;
struct XMLTagIterator;
}

namespace nolimits {
struct SupportTemplateParameter {
    std::string label;
    std::vector<SupportTemplateEnumValue> enum_values;
    double default_value = 0;
    double minimum = 0;
    double maximum = 0;
    SupportParameterType type = SupportParameterType::boolean;
    SupportParameterUnit unit = SupportParameterUnit::none;

    bool is_valid(engine::JobState& job_state) const;
    bool parse_type(engine::JobState& job_state, engine::XMLTagElement& parameter_tag, std::string& text, engine::XMLTagIterator& enum_tags, bool valid);

private:
    bool parse_enum_values(engine::JobState& job_state, engine::XMLTagElement& parameter_tag, std::string& text, engine::XMLTagIterator& enum_tags, bool valid);
};
}
