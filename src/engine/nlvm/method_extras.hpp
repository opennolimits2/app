#pragma once

#include "engine/nlvm/nlvm_method_info.hpp"

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace engine {
struct File;
}

namespace engine::nlvm {
struct MethodExtras {
    std::array<std::string, 6> texts;
    std::vector<std::string> list;
    std::vector<std::pair<std::string, std::string>> pairs;
    ApiDocumentationFlag flags = {};

    void reset();
    bool has_documentation() const;
    void write_since_and_deprecated(File* file) const;
};
}
