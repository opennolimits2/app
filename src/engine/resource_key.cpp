#include "engine/allege.hpp"
#include "engine/date_time.hpp"
#include "engine/job_state.hpp"
#include "engine/texture_load_options.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace engine {

namespace {

constexpr std::size_t RESOURCE_IDENTIFIER_STAMP_SIZE = 0x4a;
constexpr std::size_t RESOURCE_IDENTIFIER_RESERVE = 11;

}

bool resource_identifier(JobState& job, std::string& text, FilePath const& path) {
    if (path.text.empty()) {
        Tools::intern_error("Empty path");
    }
    DateTime modified;
    auto const found = job.modification_time(path, &modified);
    if (!found) {
        text.clear();
        return found;
    }
    std::array<char, RESOURCE_IDENTIFIER_STAMP_SIZE> stamp;
    std::snprintf(stamp.data(), stamp.size(), "%u,%u", modified.get_year(), modified.get_packed_fields());
    text.reserve(std::strlen(stamp.data()) + path.text.size() + RESOURCE_IDENTIFIER_RESERVE);
    text = path.text;
    text.push_back('>');
    text.append(stamp.data());
    return found;
}

bool build_resource_key(JobState& job, SharedResourceKey& key, char const* type, std::size_t size, void const* data, FilePath const& path) {
    std::string identifier;
    if (path.text.empty()) {
        Tools::intern_error("Empty path");
    }
    auto const found = resource_identifier(job, identifier, path);
    if (!found) {
        key.bytes.clear();
        return found;
    }
    auto const type_length = std::strlen(type);
    key.bytes.clear();
    auto const required = size + type_length + identifier.size() + RESOURCE_IDENTIFIER_RESERVE;
    key.bytes.reserve(required);
    key.append_text(type, true);
    auto size_value = size;
    key.append(sizeof(size_value), &size_value, true);
    if (size != 0) {
        key.append(size, data, true);
    }
    key.append(identifier.size(), identifier.data(), true);
    return found;
}

bool build_multi_path_resource_key(JobState& job, SharedResourceKey& key, char const* type, std::size_t size, void const* data,
                                   FilePath const* const* paths, std::int32_t path_count) {
    std::string identifier;
    key.bytes.clear();
    key.append_text(type, true);
    if (size != 0) {
        key.append(size, data, true);
    }
    key.append(sizeof(path_count), &path_count, true);
    for (std::int32_t index = 0; index < path_count; ++index) {
        if (!resource_identifier(job, identifier, *paths[index])) {
            key.bytes.clear();
            return false;
        }
        key.append(identifier.size(), identifier.data(), true);
    }
    return true;
}

}
