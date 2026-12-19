#include "engine/file_path.hpp"

#include "engine/engine_init_parameters.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/log_function.hpp"
#include "engine/settings_support.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/unicode.hpp"
#include "engine/unicode_character.hpp"
#include "engine/unicode_normalization.hpp"
#include "engine/utf8_path.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine {

namespace {

constexpr std::uint32_t PATH_SEPARATOR = '/';
constexpr std::size_t SCANNED_LENGTH_LIMIT = 0x7ffffffe;
constexpr std::size_t SHORT_LOCATOR_LENGTH = 2;

std::uint32_t character_at(std::vector<std::uint32_t> const& characters, std::size_t index) {
    return index < characters.size() ? characters[index] : 0;
}

std::uint32_t folded_character(std::uint32_t code_point) {
    UnicodeCharacter const character = {.value = code_point};
    return character.is_upper() ? character.to_lower() : code_point;
}

std::int32_t separator_position(std::string const& text) {
    auto limit = std::min(text.size(), SCANNED_LENGTH_LIMIT);
    auto const* data = text.data();
    for (std::size_t index = 0; index < limit; ++index) {
        if (data[index] == '/') {
            return -1;
        }
        if (data[index] == ':') {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

std::int32_t scanned_length(std::string const& text) {
    return static_cast<std::int32_t>(std::min(text.size(), SCANNED_LENGTH_LIMIT));
}

std::int32_t parent_levels(std::string const& text) {
    auto const limit = std::min(text.size(), SCANNED_LENGTH_LIMIT);
    if (limit <= 1) {
        return 0;
    }
    auto const maximum = static_cast<std::int32_t>((limit - 2) / 3 + 1);
    auto const* data = text.data();
    std::int32_t levels = 0;
    std::size_t offset = 0;
    while (levels < maximum && data[offset] == '.' && data[offset + 1] == '.' && (offset + 2 == limit || data[offset + 2] == '/')) {
        ++levels;
        offset += 3;
    }
    return levels;
}

bool is_parent_reference(char const* component, std::int32_t length) {
    if (length == 1) {
        return component[0] == '.';
    }
    if (length == 2) {
        return component[0] == '.' && component[1] == '.';
    }
    return false;
}

std::int32_t descendable_levels(std::string const& text) {
    auto position = scanned_length(text);
    if (position == 0) {
        return 0;
    }
    auto const* data = text.data();
    std::int32_t levels = 0;
    std::int32_t run = 0;
    for (std::int64_t index = static_cast<std::uint32_t>(position - 1);; --index) {
        if (data[index] != '/') {
            ++run;
        } else {
            if (run == 0 || is_parent_reference(data + static_cast<std::uint32_t>(position), run)) {
                return levels;
            }
            run = 0;
            ++levels;
        }
        --position;
        if (index <= 0) {
            break;
        }
    }
    if (run < 1 || is_parent_reference(data, run)) {
        return levels;
    }
    return levels + 1;
}

void append_component_range(std::string const& text, std::int32_t first, std::int32_t count, std::string& target) {
    auto const* data = text.data();
    auto const end = count + first;
    auto take = [&](std::int32_t slashes, char character) {
        if (slashes < first || slashes >= end) {
            return;
        }
        if (slashes > first || character != '/') {
            target.push_back(character);
        }
    };
    if (data[0] == '/') {
        if (first == 0) {
            target.push_back('/');
        }
        auto const limit = std::min(text.size(), SCANNED_LENGTH_LIMIT);
        if (limit < 2) {
            return;
        }
        std::int32_t slashes = 0;
        for (std::size_t index = 1; index != limit; ++index) {
            auto const character = data[index];
            if (character == '/') {
                ++slashes;
            }
            take(slashes, character);
        }
        return;
    }
    auto const limit = scanned_length(text);
    auto const separator = separator_position(text);
    if (separator + 1 >= limit) {
        return;
    }
    std::int32_t slashes = 0;
    for (auto index = static_cast<std::int64_t>(separator) + 1; static_cast<std::int32_t>(index) != limit; ++index) {
        auto const character = data[index];
        if (character == '/') {
            ++slashes;
        }
        take(slashes, character);
    }
}

}

FilePath::FilePath(char const* text) : text(text) {
    normalize();
}

FilePath::FilePath(std::string const& text) : text(text) {
    normalize();
}

FilePath::FilePath(std::string&& text) : text(std::move(text)) {
    normalize();
}

void FilePath::swap(FilePath& other) {
    text.swap(other.text);
}

FilePath& FilePath::assign(FilePath const& other) {
    if (this != &other) {
        text = other.text;
    }
    return *this;
}

FilePath& FilePath::assign_moved(FilePath& other) {
    text = std::move(other.text);
    return *this;
}

FilePath& FilePath::assign_text(char const* value) {
    text.assign(value);
    normalize();
    return *this;
}

FilePath& FilePath::assign_string(std::string const& value) {
    text = value;
    normalize();
    return *this;
}

FilePath& FilePath::assign_moved_string(std::string& value) {
    text.swap(value);
    normalize();
    return *this;
}

void FilePath::set_text(char const* value) {
    text.assign(value);
    normalize();
}

void FilePath::clear() {
    text.clear();
}

void FilePath::normalize() {
    trim(text);
    auto size = text.size();
    if (size != 0) {
        auto replaced = false;
        for (auto index = size; index-- > 0;) {
            if (text.data()[index] == '\\') {
                text.data()[index] = '/';
                replaced = true;
            }
        }
        if (replaced) {
            log_warning("Internal path with '\\' detected: Replacing '\\' with '/'\n");
        }
    }
    size = text.size();
    if (size >= 2 && text[size - 1] == '/') {
        text.resize(size - 1);
    }
    size = text.size();
    if (size >= 2) {
        for (auto index = size - 1; index > 0; --index) {
            if (text[index] == '/' && text[index - 1] == '/') {
                text.erase(index, 1);
            }
        }
    }
    size = text.size();
    if (size > 2 && text[size - 1] == '.' && text[size - 2] == '/') {
        text.erase(size - 2, 2);
    }
    size = text.size();
    if (size > 2 && text[0] == '.' && text[1] == '/') {
        text.erase(0, 2);
    }
    size = text.size();
    if (size >= 5) {
        auto index = size - 1;
        do {
            auto next = index - 1;
            auto const* data = text.data();
            if (data[index - 1] == '/' && data[index - 2] == '.' && data[index - 3] == '/') {
                text.erase(index - 2, 2);
                next = index - 2;
            }
            index = next;
        } while (index > 3);
    }
    auto protocol = protocol_separator();
    while (true) {
        auto limit = std::min(text.size(), SCANNED_LENGTH_LIMIT);
        if (limit <= 4) {
            return;
        }
        auto last = static_cast<std::int32_t>(limit) - 1;
        std::int64_t index = last;
        auto const* data = text.data();
        while (data[index] != '.' || data[static_cast<std::uint32_t>(index - 1)] != '.' || data[static_cast<std::uint32_t>(index - 2)] != '/' ||
               data[static_cast<std::uint32_t>(index - 3)] == '.') {
            if (index <= 4) {
                return;
            }
            --index;
        }
        auto found = static_cast<std::int32_t>(index);
        auto separator = found - 4;
        auto at_protocol = false;
        auto has_separator = false;
        for (; separator >= 0; --separator) {
            at_protocol = protocol == separator;
            if (data[static_cast<std::uint32_t>(separator)] == '/' || at_protocol) {
                has_separator = true;
                break;
            }
        }
        if (!has_separator) {
            text.erase(0, static_cast<std::size_t>(static_cast<std::int64_t>(found + 1)));
            if (!text.empty() && text[0] == '/') {
                text.erase(0, 1);
            }
            continue;
        }
        auto separator_position = static_cast<std::uint32_t>(separator);
        auto followed_by_separator = last != found && data[static_cast<std::int64_t>(found) + 1] == '/';
        if (at_protocol) {
            auto erased = followed_by_separator ? found + 1 - separator : found - separator;
            text.erase(static_cast<std::uint32_t>(separator + 1), static_cast<std::size_t>(static_cast<std::int64_t>(erased)));
        } else if (separator != 0) {
            text.erase(separator_position, static_cast<std::size_t>(static_cast<std::int64_t>(found + 1 - separator)));
        } else if (followed_by_separator) {
            text.erase(0, static_cast<std::size_t>(static_cast<std::int64_t>(found + 1)));
        } else {
            text.erase(1, static_cast<std::uint32_t>(found));
        }
    }
}

void FilePath::append_component(char const* component) {
    if (component[0] == 0) {
        return;
    }
    if (text.empty()) {
        text.assign(component);
        normalize();
        return;
    }
    if (text.back() != '/' && component[0] != '/') {
        text.push_back('/');
    }
    text.append(component);
    normalize();
}

void FilePath::append(char const* value) {
    if (value[0] == 0) {
        return;
    }
    text.append(value);
    normalize();
}

void FilePath::remove_extension() {
    auto size = text.size();
    for (auto index = size; index != 0; --index) {
        auto character = text.data()[index - 1];
        if (character == '.') {
            text.erase(index - 1, size - (index - 1));
            return;
        }
        if (character == '/') {
            return;
        }
    }
}

bool FilePath::is_local_path(bool allows_protocol) const {
    std::int32_t colon_count = 0;
    std::int32_t slashes_before_colon = 0;
    std::ptrdiff_t first_colon = -1;
    auto const* data = text.data();
    for (std::size_t index = 0; index < text.size(); ++index) {
        if (data[index] == ':') {
            if (colon_count == 0) {
                first_colon = static_cast<std::ptrdiff_t>(index);
            }
            ++colon_count;
            continue;
        }
        if (data[index] == '/' && colon_count == 0) {
            ++slashes_before_colon;
        }
    }
    if (colon_count <= 0) {
        return true;
    }
    if (colon_count != 1) {
        return false;
    }
    if (slashes_before_colon == 0) {
        return allows_protocol;
    }
    if (slashes_before_colon != 1 || first_colon != 2) {
        return false;
    }
    if (data[0] != '/') {
        return false;
    }
    return static_cast<std::uint32_t>((static_cast<std::uint8_t>(data[1]) & 0xdf) - 0x41) <= 0x19;
}

void FilePath::remove_root() {
    if (text.empty() || text[0] != '/') {
        return;
    }
    text.erase(0, 1);
    auto size = text.size();
    for (std::size_t index = 0; index < size; ++index) {
        auto character = text.data()[index];
        if (character == '/') {
            return;
        }
        if (character == ':') {
            text.erase(index, 1);
            return;
        }
    }
}

std::int32_t FilePath::protocol_separator() const {
    return separator_position(text);
}

bool FilePath::is_absolute() const {
    return text.c_str()[0] == '/';
}

bool FilePath::is_absolute_or_protocol() const {
    return text.c_str()[0] == '/' || protocol_separator() != -1;
}

bool FilePath::is_file_system_path() const {
    return text.c_str()[0] == '/' || protocol_separator() == -1;
}

bool FilePath::is_relative() const {
    return text[0] != '/' && protocol_separator() == -1;
}

bool FilePath::equals_text(char const* other) const {
    if (other == nullptr) {
        return text.empty();
    }
    return text == other;
}

void FilePath::with_suffix(char const* suffix, FilePath& result) const {
    std::string extension;
    result.assign(*this);
    result.get_extension(extension);
    result.remove_extension();
    result.append(suffix);
    result.append(extension.c_str());
}

bool FilePath::has_protocol(char const* protocol) const {
    auto const separator = separator_position(text);
    if (separator == -1) {
        return false;
    }
    auto const length = std::strlen(protocol);
    if (length != static_cast<std::size_t>(static_cast<std::int64_t>(separator))) {
        return false;
    }
    auto const* data = text.data();
    for (std::size_t index = 0; index < length; ++index) {
        if (data[index] != protocol[index]) {
            return false;
        }
    }
    return true;
}

std::int32_t FilePath::compare_case_sensitive(FilePath const& other) const {
    return std::strcmp(text.c_str(), other.text.c_str());
}

std::int32_t FilePath::compare_case_insensitive(FilePath const& other) const {
    return compare_case_insensitive_utf8(text.c_str(), other.text.c_str());
}

std::string FilePath::extension() const {
    std::string result;
    auto const* data = text.data();
    for (auto index = text.size(); index-- > 0;) {
        if (data[index] == '.') {
            result.assign(data + index);
            return result;
        }
        if (data[index] == '/') {
            return result;
        }
    }
    return result;
}

void FilePath::get_extension(std::string& extension) const {
    auto const* data = text.data();
    for (auto index = text.size(); index-- > 0;) {
        if (data[index] == '.') {
            extension.assign(data + index);
            return;
        }
        if (data[index] == '/') {
            break;
        }
    }
    extension.clear();
}

void FilePath::get_directory(FilePath& directory) const {
    auto size = text.size();
    auto index = size;
    while (index != 0) {
        --index;
        if (text.data()[index] == '/') {
            directory.text = text;
            if (index != 0 || size < 2) {
                directory.text.erase(index, size - index);
                return;
            }
            directory.text.erase(1, size - 1);
            return;
        }
    }
    directory.text.clear();
}

void FilePath::get_native_text(std::string& native_text) const {
    native_text = utf8_text(native_path());
}

std::filesystem::path FilePath::native_path() const {
    auto const internal_text = normalized_nfc(text);
    std::string generic_text(internal_text);
    if (platform_has_root_names() && internal_text.size() >= 2 && internal_text.front() == '/') {
        std::string_view const internal_view(internal_text);
        auto const root_end = internal_view.find('/', 1);
        auto const root = internal_view.substr(1, root_end == std::string_view::npos ? std::string_view::npos : root_end - 1);
        auto const remainder = root_end == std::string_view::npos ? std::string_view("/") : internal_view.substr(root_end);
        if (root.find(':') != std::string_view::npos) {
            generic_text = std::string(root).append(remainder);
        } else {
            generic_text = std::string("//").append(root).append(remainder);
        }
    }
    auto native = utf8_path(generic_text);
    native.make_preferred();
    return native;
}

void FilePath::set_native_text(std::filesystem::path const& native) {
    auto const generic_text = generic_utf8_text(native);
    auto const root_name = generic_utf8_text(native.root_name());
    auto const generic_remainder = std::string_view(generic_text).substr(root_name.size());
    std::string internal_text(generic_remainder);
    if (!root_name.empty()) {
        internal_text = "/";
        if (auto const name_start = root_name.find_first_not_of('/'); name_start != std::string::npos) {
            internal_text.append(std::string_view(root_name).substr(name_start));
        }
        internal_text.append(generic_remainder);
    }
    text = normalized_nfc(internal_text);
    normalize();
}

void FilePath::get_text(std::string& value) const {
    value = text;
}

void FilePath::get_protocol(std::string& protocol) const {
    auto const separator = protocol_separator();
    protocol.clear();
    if (separator == -1) {
        return;
    }
    protocol.insert(0, text.data(), static_cast<std::size_t>(static_cast<std::int64_t>(separator)));
}

void FilePath::set_protocol(char const* protocol) {
    if (text.c_str()[0] == '/') {
        return;
    }
    remove_protocol();
    std::string prefixed(protocol);
    if (prefixed.empty()) {
        return;
    }
    if (prefixed.size() <= SHORT_LOCATOR_LENGTH) {
        log_warning("locator too short: '%s'\n", protocol);
    }
    prefixed.push_back(':');
    prefixed.append(text.data(), text.size());
    text.swap(prefixed);
}

void FilePath::remove_protocol() {
    auto const separator = protocol_separator();
    if (separator < 0) {
        return;
    }
    text.erase(0, static_cast<std::uint32_t>(separator + 1));
}

std::int32_t FilePath::component_count() const {
    auto const limit = scanned_length(text);
    auto const start = protocol_separator() + 1;
    if (start >= limit) {
        return 0;
    }
    auto const* data = text.data();
    std::int32_t slashes = 0;
    for (auto index = static_cast<std::int64_t>(start); index < limit; ++index) {
        if (data[index] == '/') {
            ++slashes;
        }
    }
    return data[0] == '/' ? slashes : slashes + 1;
}

void FilePath::get_components(std::int32_t first, std::int32_t count, std::string& components) const {
    std::string separate;
    auto const aliased = &components == &text;
    auto& target = aliased ? separate : components;
    target.clear();
    if (count >= 1) {
        append_component_range(text, first, count, target);
    }
    if (aliased) {
        components = std::move(separate);
    }
}

void FilePath::get_file_name(std::string& name) const {
    auto const last = component_count() - 1;
    if (last > 0) {
        get_components(last, 1, name);
        return;
    }
    if (&name != &text) {
        name = text;
    }
    auto const separator = separator_position(name);
    if (separator < 0) {
        return;
    }
    name.erase(0, static_cast<std::uint32_t>(separator + 1));
}

std::string FilePath::file_name() const {
    std::string name;
    get_file_name(name);
    return name;
}

FilePath FilePath::directory() const {
    FilePath parent;
    get_directory(parent);
    return parent;
}

void FilePath::reduce_to_file_name() {
    std::string name;
    get_file_name(name);
    text.swap(name);
}

void FilePath::reduce_to_directory() {
    FilePath parent;
    get_directory(parent);
    text.swap(parent.text);
}

bool FilePath::is_appendable_to(FilePath const& base) const {
    if (text.c_str()[0] == '/' || protocol_separator() != -1) {
        return base.text.empty();
    }
    return descendable_levels(base.text) >= parent_levels(text);
}

bool FilePath::append_path(FilePath const& relative) {
    if (!relative.is_appendable_to(*this)) {
        return false;
    }
    if (relative.text.empty()) {
        return true;
    }
    if (relative.text[0] != '/') {
        auto const size = text.size();
        if (size != 0 && text[size - 1] != '/') {
            auto const separator = protocol_separator();
            if (separator == -1 || size - 1 > static_cast<std::size_t>(static_cast<std::int64_t>(separator))) {
                text.push_back('/');
            }
        }
    }
    text.append(relative.text.data(), relative.text.size());
    normalize();
    return true;
}

bool FilePath::prepend_path(FilePath const& base) {
    if (!is_appendable_to(base)) {
        return false;
    }
    FilePath combined(base);
    auto const appended = combined.append_path(*this);
    if (appended) {
        swap(combined);
    }
    return appended;
}

void FilePath::resolve_relative(FilePath const& path, FilePath& result) const {
    auto const is_relative = path.text[0] != '/' && path.protocol_separator() == -1;
    if (!is_relative || path.text.empty() || text.empty() || !path.is_appendable_to(*this)) {
        result.assign(path);
        return;
    }
    if (&path == &result) {
        FilePath combined(*this);
        combined.append_path(path);
        result.assign_moved(combined);
        return;
    }
    result.assign(*this);
    result.append_path(path);
}

bool FilePath::relative_path_to(FilePath const& path, FilePath& result, bool allow_parent_steps) const {
    if (path.text.empty()) {
        result.clear();
        return true;
    }
    if (path.text[0] != '/' && path.protocol_separator() != -1) {
        if (&path != &result) {
            result.assign(path);
        }
        return true;
    }
    if (path.text[0] == '/') {
        if (&path == &result) {
            FilePath converted(path);
            auto const relative = converted.make_relative(*this, result, allow_parent_steps);
            if (!relative) {
                result.assign_moved(converted);
            }
            return relative;
        }
        if (path.make_relative(*this, result, allow_parent_steps)) {
            return true;
        }
        result.assign(path);
        return false;
    }
    FilePath absolute(application_directory());
    if (absolute.append_path(path)) {
        if (absolute.make_relative(*this, result, allow_parent_steps)) {
            return true;
        }
        result.assign_moved(absolute);
        return false;
    }
    path.get_file_name(absolute.text);
    result.assign(*this);
    if (result.append_path(absolute)) {
        return true;
    }
    result.assign_moved(absolute);
    return false;
}

bool FilePath::relative_path_via_original(FilePath const& path, FilePath& result) const {
    return relative_path_to(path, result, false);
}

bool FilePath::make_relative(FilePath const& base, FilePath& result, bool allow_parent_steps) const {
    if (base.text[0] != '/' || text[0] != '/') {
        return false;
    }
    auto const case_sensitive = System::file_system_case_sensitive();
    auto const comparison = case_sensitive ? std::strcmp(text.c_str(), base.text.c_str())
                                           : compare_case_insensitive_utf8(text.c_str(), base.text.c_str());
    if (comparison == 0) {
        result.text.clear();
        return true;
    }
    if (!System::paths_on_same_volume(*this, base)) {
        return false;
    }
    std::vector<std::uint32_t> own_characters;
    std::vector<std::uint32_t> base_characters;
    if (!utf8_to_unicode(text.c_str(), own_characters)) {
        log_error("Cannot decode path from utf-8 to utf-32: %s\n", text.c_str());
        return false;
    }
    if (!utf8_to_unicode(base.text.c_str(), base_characters)) {
        log_error("Cannot decode path from utf-8 to utf-32: %s\n", base.text.c_str());
        return false;
    }
    auto const shared = std::min(own_characters.size(), base_characters.size());
    std::size_t boundary = 0;
    std::size_t mismatch = 0;
    bool mismatched = false;
    for (; mismatch < shared; ++mismatch) {
        auto const own = own_characters[mismatch];
        auto const other = base_characters[mismatch];
        if (case_sensitive ? other != own : folded_character(other) != folded_character(own)) {
            mismatched = true;
            break;
        }
    }
    if (mismatched) {
        auto position = mismatch;
        while (true) {
            if (position == 0) {
                return false;
            }
            --position;
            if (base_characters[position] == PATH_SEPARATOR) {
                break;
            }
        }
        boundary = position;
    } else if (shared < own_characters.size()) {
        boundary = shared;
        if (own_characters[boundary] != PATH_SEPARATOR && character_at(base_characters, boundary) != PATH_SEPARATOR) {
            while (true) {
                if (boundary == 0) {
                    return false;
                }
                --boundary;
                if (base_characters[boundary] == PATH_SEPARATOR) {
                    break;
                }
            }
        }
    } else {
        boundary = shared;
    }
    if (!allow_parent_steps && boundary < base_characters.size()) {
        return false;
    }
    std::vector<std::uint32_t> relative;
    if (allow_parent_steps) {
        for (auto index = boundary; index < base_characters.size(); ++index) {
            if (base_characters[index] == PATH_SEPARATOR) {
                relative.insert(relative.end(), {'.', '.', '/'});
            }
        }
    }
    if (boundary != own_characters.size()) {
        relative.insert(relative.end(), own_characters.begin() + static_cast<std::ptrdiff_t>(boundary) + 1, own_characters.end());
    }
    unicode_to_utf8(relative, result.text);
    return true;
}

void FilePath::find_files_recursively_in(char const* pattern, std::vector<FilePath>& files, bool case_insensitive) const {
    auto subdirectories = find_files(*this, "*", case_insensitive);
    auto* const first_subdirectory = subdirectories.get();
    for (auto* entry = first_subdirectory; entry != nullptr; entry = entry->next.get()) {
        if (entry->type != FileFindType::directory) {
            continue;
        }
        FilePath directory;
        directory.text = entry->path;
        directory.find_files_recursively_in(pattern, files, case_insensitive);
    }
    auto matches = find_files(*this, pattern, case_insensitive);
    subdirectories.reset();
    auto* const first_match = matches.get();
    if (first_match == nullptr) {
        return;
    }
    for (auto* entry = first_match; entry != nullptr; entry = entry->next.get()) {
        if (entry->type == FileFindType::directory) {
            continue;
        }
        files.emplace_back().text = entry->path;
    }
}

void FilePath::find_files_recursively(char const* pattern, std::vector<FilePath>& files, bool case_insensitive) const {
    files.clear();
    find_files_recursively_in(pattern, files, case_insensitive);
}

bool FilePath::correct_case(FilePath& corrected) const {
    FilePath result;
    auto found = false;
    if (!text.empty()) {
        auto const count = component_count();
        FilePath prefix;
        FilePath component;
        if (count - 1 == 0) {
            get_components(0, 1, component.text);
            FilePath root;
            root.assign_text("/");
            auto entries = System::find_files(root, "*", true);
            for (auto* entry = entries.get(); entry != nullptr; entry = entry->next.get()) {
                if (compare_case_insensitive_utf8(entry->name.c_str(), component.text.c_str()) == 0) {
                    result.text = entry->path;
                    found = true;
                    break;
                }
            }
        } else if (count - 2 >= 0) {
            auto ok = true;
            for (std::int32_t index = 0; index != count - 1; ++index) {
                get_components(0, index + 1, prefix.text);
                get_components(index + 1, 1, component.text);
                auto entries = System::find_files(prefix, "*", true);
                if (entries.get() == nullptr) {
                    return false;
                }
                auto* entry = entries.get();
                std::int32_t comparison = 0;
                for (; entry != nullptr; entry = entry->next.get()) {
                    comparison = compare_case_insensitive_utf8(entry->name.c_str(), component.text.c_str());
                    if (comparison == 0) {
                        break;
                    }
                }
                if (entry == nullptr) {
                    ok = false;
                } else if (index == count - 2) {
                    result.text = entry->path;
                }
                if (comparison != 0) {
                    break;
                }
            }
            found = ok;
        } else {
            found = true;
        }
    } else {
        found = true;
    }
    if (!found) {
        return false;
    }
    corrected.assign(result);
    return true;
}

bool FilePath::make_relative_checked(FilePath const& path, FilePath& result, bool mentions_other_computers) const {
    if (relative_path_to(path, result, false)) {
        return true;
    }
    std::string message = "The path '";
    {
        std::string path_text;
        path.get_text(path_text);
        message.append(path_text);
    }
    message.append("' lies outside of the base path '");
    {
        std::string base_text;
        get_text(base_text);
        message.append(base_text);
    }
    message.append("'.\nIt is not recommended to use files outside of base paths, because they must be stored as absolute paths.\n");
    if (mentions_other_computers) {
        message.append("When the park will be loaded on a different computer, files from absolute paths might not be found on these unless a park package is "
    "created.\n");
    }
    message.append("Use this path anyway?");
    auto const buttons = gui::MessageDialogFlag::yes_no | gui::MessageDialogFlag::warning_icon;
    return gui::MessageDialog::show_modal(EngineInitParameters::instance().application_name.c_str(), message.c_str(), &buttons) == gui::DialogResult::answered_yes;
}

void FilePath::join_relative_paths(std::size_t count, FilePath const* paths, bool unidentified, std::string& joined) const {
    std::vector<FilePath> relative(count);
    for (std::size_t index = 0; index != count; ++index) {
        relative_path_to(paths[index], relative[index], false);
    }
    join_file_paths(count, relative.data(), unidentified, joined);
}

void FilePath::resolve_relative_paths(char const* paths, bool unidentified, std::vector<FilePath>& result) const {
    FilePath resolved;
    std::string const paths_text(paths);
    parse_file_paths(paths_text, unidentified, false, result);
    for (auto& path : result) {
        resolve_relative(path, resolved);
        path.assign(resolved);
    }
}

std::int32_t FilePath::protocol_separator_index(char const* path_text) {
    for (std::int32_t index = 0;; ++index) {
        auto const character = path_text[index];
        if (character == ':') {
            return index;
        }
        if (character == 0 || character == '/' || character == '\\') {
            return -1;
        }
    }
}

bool FilePath::contains_directory_separator(char const* path_text) {
    for (auto const* cursor = path_text; *cursor != 0; ++cursor) {
        if (*cursor == '/' || *cursor == '\\') {
            return true;
        }
    }
    return false;
}

void FilePath::remove_invalid_file_name_characters(std::string& name) {
    for (auto index = name.size(); index-- > 0;) {
        switch (name[index]) {
        case '\0':
        case '\t':
        case '\n':
        case '\r':
        case '"':
        case '$':
        case '\'':
        case '*':
        case '/':
        case '<':
        case '>':
        case '?':
        case '\\':
            name.erase(index, 1);
            break;
        default:
            break;
        }
    }
}

bool FilePath::is_valid_file_name(std::string const& name) {
    auto cleaned = name;
    remove_invalid_file_name_characters(cleaned);
    return cleaned.size() == name.size();
}

bool FilePath::validate_text(char const* path_text, bool allow_protocol, bool allow_directories) {
    auto const separator = protocol_separator_index(path_text);
    if (!allow_directories && contains_directory_separator(path_text)) {
        return false;
    }
    auto const* remainder = path_text;
    if (separator >= 2) {
        if (!allow_protocol) {
            return false;
        }
        remainder = path_text + static_cast<std::uint32_t>(separator) + 1;
        if (System::is_absolute_path_text(remainder)) {
            return false;
        }
    }
    return System::is_valid_relative_path_text(remainder);
}

bool FilePath::is_valid_text(char const* path_text) {
    auto protocol_possible = true;
    auto after_slash = false;
    auto seen_slash = false;
    for (;; ++path_text) {
        auto const character = *path_text;
        if (character == 0) {
            return !after_slash;
        }
        if (character == '\\') {
            return false;
        }
        if (character == ':') {
            if (!protocol_possible || seen_slash) {
                return false;
            }
            protocol_possible = false;
            after_slash = false;
            continue;
        }
        if (character == '/') {
            if (after_slash) {
                return false;
            }
            after_slash = true;
            seen_slash = true;
            continue;
        }
        after_slash = false;
    }
}
}
