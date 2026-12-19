#pragma once

#include "engine/file_path.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace engine {

void parse_file_paths(std::string const& text, bool, bool semicolon_separated, std::vector<FilePath>& paths);
void split_escaped(char separator, char escape, char const* text, std::vector<std::string>& parts);
void join_escaped(char separator, char escape, std::vector<std::string> const& parts, std::string& text);
void join_file_paths(std::size_t count, FilePath const* paths, bool, std::string& text);

}
