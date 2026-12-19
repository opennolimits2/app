#pragma once

#include <cstddef>
#include <vector>

namespace engine::collada {

bool parse_double(char const* text, std::size_t length, std::vector<char>& buffer, double& value);
bool parse_doubles(char const* text, std::size_t count, std::vector<char>& buffer, double* values);

}
