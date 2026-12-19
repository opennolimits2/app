#pragma once

#include <cstdint>
#include <vector>

namespace engine {

bool wildcard_match(char const* text, char const* pattern, bool case_insensitive);

}
