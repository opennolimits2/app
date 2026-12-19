#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace engine {
struct FilePath {
    std::string text;

    FilePath() = default;
    explicit FilePath(char const* text);
    explicit FilePath(std::string const& text);
    explicit FilePath(std::string&& text);

    bool operator==(FilePath const&) const = default;
    void swap(FilePath& other);
    FilePath& assign(FilePath const& other);
    FilePath& assign_moved(FilePath& other);
    FilePath& assign_text(char const* text);
    FilePath& assign_string(std::string const& text);
    FilePath& assign_moved_string(std::string& text);
    void set_text(char const* text);
    void clear();
    void normalize();
    void append_component(char const* component);
    void append(char const* text);
    void remove_extension();
    bool is_local_path(bool allows_protocol) const;
    bool is_absolute() const;
    bool is_absolute_or_protocol() const;
    bool is_file_system_path() const;
    bool is_relative() const;
    bool equals_text(char const* other) const;
    void with_suffix(char const* suffix, FilePath& result) const;
    void remove_root();
    std::int32_t protocol_separator() const;
    bool has_protocol(char const* protocol) const;
    std::int32_t compare_case_sensitive(FilePath const& other) const;
    std::int32_t compare_case_insensitive(FilePath const& other) const;
    std::string extension() const;
    void get_extension(std::string& extension) const;
    void get_directory(FilePath& directory) const;
    void get_native_text(std::string& native_text) const;
    void set_native_text(std::filesystem::path const& native);
    std::filesystem::path native_path() const;
    void get_text(std::string& value) const;
    void get_protocol(std::string& protocol) const;
    void remove_protocol();
    void set_protocol(char const* protocol);
    std::int32_t component_count() const;
    void get_components(std::int32_t first, std::int32_t count, std::string& components) const;
    void get_file_name(std::string& name) const;
    std::string file_name() const;
    FilePath directory() const;
    void reduce_to_file_name();
    void reduce_to_directory();
    bool is_appendable_to(FilePath const& base) const;
    bool append_path(FilePath const& relative);
    bool prepend_path(FilePath const& base);
    void resolve_relative(FilePath const& path, FilePath& result) const;
    bool relative_path_to(FilePath const& path, FilePath& result, bool allow_parent_steps) const;
    bool correct_case(FilePath& corrected) const;
    bool relative_path_via_original(FilePath const& path, FilePath& result) const;
    bool make_relative_checked(FilePath const& path, FilePath& result, bool mentions_other_computers) const;
    bool make_relative(FilePath const& base, FilePath& result, bool allow_parent_steps) const;
    void find_files_recursively_in(char const* pattern, std::vector<FilePath>& files, bool case_insensitive) const;
    void find_files_recursively(char const* pattern, std::vector<FilePath>& files, bool case_insensitive) const;
    void resolve_relative_paths(char const* paths, bool unidentified, std::vector<FilePath>& result) const;
    void join_relative_paths(std::size_t count, FilePath const* paths, bool unidentified, std::string& joined) const;
    static void remove_invalid_file_name_characters(std::string& name);
    static bool is_valid_file_name(std::string const& name);
    static bool validate_text(char const* path_text, bool allow_protocol, bool allow_directories);
    static bool is_valid_text(char const* path_text);

private:
    static std::int32_t protocol_separator_index(char const* path_text);
    static bool contains_directory_separator(char const* path_text);
};
}
