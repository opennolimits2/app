#pragma once

#include "engine/file_path.hpp"
#include "nolimits/support_template_or_prefab.hpp"
#include "nolimits/support_template_parameter.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine {
struct JobState;
struct XMLTagElement;
}

namespace nolimits {
struct SupportRailConnector;

struct SupportPrefab : SupportTemplateOrPrefab {
    std::string description;
    engine::FilePath preview;
    engine::FilePath classpath;
    std::string class_name;
    std::array<SupportTemplateParameter, 8> parameters;
    std::int32_t parameter_count;

    bool load(engine::JobState& job_state, engine::FilePath const& path);
    bool parse(engine::JobState& job_state, engine::XMLTagElement* tag, engine::FilePath const& path);
    std::int32_t variant_index(SupportRailConnector const& connector, std::int32_t slot) const;
};
}
