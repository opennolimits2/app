#include "engine/shader_defines.hpp"

#include "engine/allege.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace engine {
namespace {
constexpr std::size_t MINIMUM_QUOTED_SIZE = 2;
}

void ShaderDefineToken::merge_string_literals(ShaderDefineToken const& second) {
    ASSERT(text.size() >= MINIMUM_QUOTED_SIZE);
    ASSERT(text.front() == '"');
    ASSERT(text.back() == '"');

    ASSERT(second.text.size() >= MINIMUM_QUOTED_SIZE);
    ASSERT(second.text.front() == '"');
    ASSERT(second.text.back() == '"');

    if (second.text.size() < 3) {
        return;
    }
    text.pop_back();
    text.append(second.text, 1, second.text.size() - 2);
    text.push_back('"');
}
}
