#pragma once

#include <string>

namespace engine {

void assign_wide_from_utf8(std::wstring& target, char const* text);
std::string utf8_from_wide(std::wstring const& text);
void lowercase_wide(std::wstring& text);

}
