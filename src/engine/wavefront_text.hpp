#pragma once

#include <string>

namespace engine {

bool next_wavefront_token(std::string& line, std::string& token, bool skips_trailing_whitespace);
bool next_wavefront_float(std::string& line, std::string& token, float& value);

}
