#pragma once

#include "engine/file_path.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/method_info.hpp"
#include "engine/nlvm/nlvm_method_info.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct JobState;
}

namespace engine::nlvm {
struct FieldInfo;

struct ApiDocumentationGenerator {
    FilePath directory;
    FilePath output_directory;
    std::string header;
    std::string footer;
    bool stub_mode;

    ApiDocumentationGenerator();

    void apply_path_template(FilePath const& path, std::string& text) const;
    bool generate_class_documentation(JobState& job, ClassFile* class_file);
    void write_index(std::vector<std::string> const& names);
    void generate(std::vector<ClassSourcePath> const& roots);

private:
    static void write_table_header(File* file, char const* cell, char const* heading);
    static void split_return_type(std::string const& descriptor, std::string& readable_type, std::string& raw_type);
    static void delete_output_files(FilePath const& directory, bool remove_stub_files);
    static void write_field_stub(File* file, void const*, FieldInfo const* field);
    static void write_method_stub(File* file, ClassFile const* class_file, MethodInfo const* method);
    static void write_field_html(File* file, ClassFile const* class_file, FieldInfo const* field, bool summary, std::int32_t index, std::uint64_t,
                                 FilePath const* output_directory);
    static void write_method_html(File* file, ClassFile const* class_file, MethodInfo const* method, bool summary, std::int32_t index, std::uint64_t,
                                  FilePath const* output_directory);
};
}
