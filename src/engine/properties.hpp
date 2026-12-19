#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>

namespace engine {
struct File;
struct JobState;
struct XMLDocument;

enum class PropertiesLoadFlag : std::uint32_t {
    ignore_missing_file = 0x1,
    warn_duplicates = 0x2,
};

struct Properties {
    std::map<std::string, std::string, std::less<>> values;

    std::string const* find(std::string const& key) const;
    std::string const* find_by_name(char const* key) const;
    bool get_text_by_name(char const* key, std::string& text) const;
    bool get_double_by_name(char const* key, double& value) const;
    bool get_float(std::string const& key, float& value) const;
    bool get_float_by_name(char const* key, float& value) const;
    bool get_int32(std::string const& key, std::int32_t& value) const;
    bool get_int32_by_name(char const* key, std::int32_t& value) const;
    bool get_int64_by_name(char const* key, std::int64_t& value) const;
    bool get_bool(std::string const& key, bool& value) const;
    bool get_bool_by_name(char const* key, bool& value) const;
    bool get_color_by_name(char const* key, PackedColor& color) const;
    static bool parse_bool(std::string const* text, bool& value);

    void set_text(std::string const& key, char const* text);
    void set_string(std::string const& key, std::string const& text);
    void set_string_by_name(char const* key, std::string const& text);
    void set_double(std::string const& key, double value);
    void set_double_by_name(char const* key, double value);
    void set_int32(std::string const& key, std::int32_t value);
    void set_int32_by_name(char const* key, std::int32_t value);
    void set_int64(std::string const& key, std::int64_t value);
    void set_int64_by_name(char const* key, std::int64_t value);
    void set_bool(std::string const& key, bool value);
    void set_bool_by_name(char const* key, bool value);
    void set_color_by_name(char const* key, PackedColor color);

    bool load(JobState& job_state, FilePath const& path, std::int32_t const& flags, FilePath const& fallback_path);
    bool load_without_fallback(JobState& job_state, FilePath const& path, std::int32_t const& flags);
    bool load_file(JobState& job_state, File* file, std::uint32_t const& flags);
    bool from_xml(JobState& job_state, FilePath const& path, XMLDocument const& document, std::uint32_t const& flags);
    void to_xml(XMLDocument& document) const;
    bool save_file(JobState& job_state, File* file) const;
    bool save(JobState& job_state, FilePath const& path, FilePath const* previous_path) const;
    bool load_properties(JobState& job_state, FilePath const& path, std::int32_t const& flags, FilePath const* fallback_path);
};
}
