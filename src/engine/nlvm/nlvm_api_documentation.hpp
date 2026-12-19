#pragma once

#include "engine/file_path.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/method_info.hpp"
#include "engine/nlvm/nlvm_method_info.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct File;
struct JobState;
}

namespace engine::nlvm {
struct ClassFile;
struct FieldInfo;
struct MethodInfo;

void collect_class_names(FilePath const& directory, std::vector<std::string>& names);

void write_javadoc(File* file, MethodExtras const* extras, bool indented);
void write_class_link(File* file, FilePath const* output_directory, std::string const* class_name, std::string const* type_name);
void write_type_link(File* file, std::string const* descriptor, std::string const* type, FilePath const* output_directory,
                     std::string const* class_name);
}
