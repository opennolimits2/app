#pragma once

#include "engine/file_path.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {

struct JobState;
struct XMLTagElement;
struct XMLTagIterator;

}

namespace nolimits {
struct SupportRailConnector;

enum class SupportTemplateType {
    none,
    free_node,
    footer,
    rail_connector,
};

enum class SupportParameterType {
    boolean,
    integer,
    floating,
    enumeration,
};

enum class SupportParameterUnit {
    none,
    distance,
};

struct SupportTemplateEnumValue {
    std::string text;
    std::int32_t value;
};

struct SupportTemplateOrPrefab {
    virtual ~SupportTemplateOrPrefab() = default;

    SupportTemplateType type = SupportTemplateType::none;
};

}
