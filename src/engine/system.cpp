#include "engine/system.hpp"

#include "engine/file_path.hpp"
#include "engine/file.hpp"
#include "engine/file_find.hpp"
#include "engine/file_permission.hpp"
#include "engine/intern/normal_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/last_error.hpp"
#include "engine/unicode_character.hpp"
#include "engine/unicode.hpp"
#include "engine/utf8_path.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <new>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace engine {

namespace {

#ifdef __APPLE__
constexpr KeyCode SHORTCUT_KEY_CODE = KeyCode::command;
#else
constexpr KeyCode SHORTCUT_KEY_CODE = KeyCode::control;
#endif
constexpr std::int32_t DELETE_KEY_CODE = 5;

}

bool System::is_locator(FilePath const& path) {
    return path.text.c_str()[0] != '/' && path.protocol_separator() != -1;
}

std::filesystem::path System::temporary_directory() {
    std::error_code error;
    auto directory = std::filesystem::temp_directory_path(error);
    if (error || directory.empty()) {
        directory = std::filesystem::current_path(error);
    }
    return directory;
}

std::FILE* System::open_unique_file(std::string& name) {
    constexpr std::string_view NAME_CHARACTERS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    auto const unique_part = name.begin() + static_cast<std::ptrdiff_t>(name.find_last_not_of('X') + 1);
    std::random_device random;
    std::uniform_int_distribution<std::size_t> character(0, NAME_CHARACTERS.size() - 1);
    for (;;) {
        std::generate(unique_part, name.end(), [&] { return NAME_CHARACTERS[character(random)]; });
        errno = 0;
        if (auto* const stream = std::fopen(name.c_str(), "w+bx"); stream != nullptr) {
            std::error_code ignored;
            std::filesystem::permissions(utf8_path(name), std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, ignored);
            return stream;
        }
        if (errno != EEXIST) {
            return nullptr;
        }
    }
}

bool System::remove_file(FilePath const& path) {
    std::string native;
    path.get_native_text(native);
    auto const result = std::remove(native.c_str());
    if (result != 0) {
        set_last_error_from_errno();
    }
    return result == 0;
}

void System::mac_roman_to_utf8(char const* text, std::string& converted) {
    converted.clear();
    if (text == nullptr) {
        return;
    }
    for (; *text != '\0'; ++text) {
        UnicodeCharacter{.value = mac_roman_to_unicode(static_cast<std::uint8_t>(*text))}.append_utf8(converted);
    }
}

void System::yield_thread() {
    std::this_thread::yield();
}

KeyCode System::shortcut_modifier_key() {
    return SHORTCUT_KEY_CODE;
}

KeyCode System::multi_select_modifier_key() {
    return SHORTCUT_KEY_CODE;
}

std::int32_t System::delete_key() {
    return DELETE_KEY_CODE;
}

void System::sleep(std::uint32_t milliseconds) {
    if (milliseconds == 0) {
        yield_thread();
        return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

std::uint64_t System::nanoseconds_to_microseconds(std::uint64_t nanoseconds) {
    return nanoseconds / 1000;
}

void System::get_current_directory(FilePath& directory) {
    std::error_code error;
    auto const current = std::filesystem::current_path(error);
    if (error) {
        directory.clear();
        return;
    }
    directory.set_native_text(current);
}

bool System::change_directory(FilePath const& directory) {
    std::error_code error;
    std::filesystem::current_path(directory.native_path(), error);
    return !error;
}

bool System::get_user_name(std::string& name) {
    auto const* user = std::getenv("USER");
    if (user == nullptr) {
        user = std::getenv("USERNAME");
    }
    if (user != nullptr) {
        name.assign(user);
        return true;
    }
    set_last_error("USER environment variable not set");
    name.clear();
    return false;
}

void System::get_temporary_directory(FilePath& directory) {
    directory.set_native_text(temporary_directory());
}

bool System::path_exists(FilePath const& path) {
    if (path.text.empty()) {
        return false;
    }
    std::error_code error;
    return std::filesystem::exists(path.native_path(), error);
}

bool System::path_is_directory(FilePath const& path) {
    if (is_locator(path)) {
        throw std::runtime_error("System::pathIsDirectory called with locator path");
    }
    std::error_code error;
    return std::filesystem::is_directory(path.native_path(), error);
}

FilePermission System::get_file_permission(FilePath const& path) {
    if (is_locator(path)) {
        throw std::runtime_error("System::getFilePermission called with locator path");
    }
    auto const native_path = path.native_path();
    std::error_code error;
    if (!std::filesystem::exists(native_path, error)) {
        return {.failed = true, .missing = true};
    }
    auto const readable = std::ifstream(native_path).is_open();
    auto const writable = std::fstream(native_path, std::ios::in | std::ios::out).is_open();
    return {.writable = writable, .readable = readable, .exists = true};
}

std::int64_t System::file_size(FilePath const& path) {
    std::error_code error;
    auto const size = std::filesystem::file_size(path.native_path(), error);
    if (error) {
        set_last_error(error.message().c_str());
        return -1;
    }
    return static_cast<std::int64_t>(size);
}

bool System::remove_directory(FilePath const& path, bool remove_files, bool remove_subdirectories) {
    if (remove_files || remove_subdirectories) {
        auto found = find_files(path, "*", true);
        for (auto* entry = found.get(); entry != nullptr; entry = found.get()) {
            FilePath entry_path;
            entry_path.text = entry->path;
            if (entry->type == FileFindType::directory) {
                if (remove_subdirectories) {
                    remove_directory(entry_path, true, true);
                }
            } else if (remove_files) {
                remove_file(entry_path);
            }
            found = entry->get_next();
        }
    }
    auto const native_path = path.native_path();
    std::error_code error;
    auto const status = std::filesystem::symlink_status(native_path, error);
    if (!error && !std::filesystem::is_directory(status)) {
        error = std::make_error_code(std::errc::not_a_directory);
    }
    if (!error) {
        std::filesystem::remove(native_path, error);
    }
    if (error) {
        set_last_error(error.message().c_str());
        return false;
    }
    return true;
}

bool System::rename_file(FilePath const& source, FilePath const& destination) {
    std::string source_native;
    std::string destination_native;
    source.get_native_text(source_native);
    destination.get_native_text(destination_native);
    return std::rename(source_native.c_str(), destination_native.c_str()) == 0;
}

IntrusivePointer<File> System::create_temporary_file() {
    IntrusivePointer<File> result;
    std::string native;
    {
        FilePath directory;
        directory.set_native_text(temporary_directory());
        if (!directory.text.empty()) {
            directory.append_component("temp_nl3d_XXXXXXXX");
            directory.get_native_text(native);
        }
    }
    if (native.empty()) {
        return result;
    }
    auto* const stream = open_unique_file(native);
    if (stream == nullptr) {
        set_last_error_from_errno();
        return result;
    }
    FilePath file_path;
    file_path.set_native_text(utf8_path(native));
    std::FILE* handle = stream;
    try {
        result = IntrusivePointer<File>(new intern::NormalFile(handle, true, true, true, file_path, true));
    } catch (...) {
        if (handle != nullptr) {
            std::fclose(std::exchange(handle, nullptr));
        }
        throw;
    }
    if (handle != nullptr) {
        std::fclose(std::exchange(handle, nullptr));
    }
    return result;
}

float& System::display_scale_factor() {
    static float factor = 1.0f;
    return factor;
}

bool System::lcd_font_smoothing_supported() {
    return true;
}

std::uint32_t System::processor_information(ProcessorInformation which) {
    switch (which) {
    case ProcessorInformation::logical_processor_count:
        return logical_processor_count();
    case ProcessorInformation::physical_processor_count:
        return physical_processor_count();
    case ProcessorInformation::processor_package_count:
        return processor_package_count();
    case ProcessorInformation::has_performance_levels:
        return performance_level_count() > 1;
    case ProcessorInformation::cache_line_size:
        return cache_line_size();
    default:
        return 0;
    }
}

bool System::get_parent_process_path(std::string& path) {
    path.clear();
    return false;
}

bool System::is_separator(char character) {
    return character == '/' || character == '\\';
}

bool System::is_ascii_letter(char character) {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z');
}

bool System::is_forbidden_name_character(char character) {
    return std::string_view("\"*<>?|").find(character) != std::string_view::npos;
}

bool System::is_absolute_path_text(char const* text) {
    if (text[0] == '/') {
        return true;
    }
    if (text[0] == '\\') {
        return text[1] == '\\';
    }
    return is_ascii_letter(text[0]) && text[1] == ':';
}

bool System::is_valid_relative_path_text(char const* text) {
    for (std::size_t index = 0; text[index] != 0; ++index) {
        auto const character = text[index];
        if (is_forbidden_name_character(character)) {
            return false;
        }
        if (character == ':') {
            if (index != 1 || !is_ascii_letter(text[0]) || !is_separator(text[2])) {
                return false;
            }
            continue;
        }
        if (index > 1 && is_separator(character) && is_separator(text[index - 1])) {
            return false;
        }
    }
    return true;
}

LastError* System::current_last_error() {
    thread_local std::unique_ptr<LastError> error;
    if (error != nullptr) {
        return error.get();
    }
    error = std::make_unique<LastError>(LastError{
        .random = {.state = ++last_error_count()},
        .parallel_slot = {.index = 0, .count = -1},
    });
    return error.get();
}

void System::set_last_error(char const* message) {
    current_last_error()->set(message);
}

void System::set_last_error_from_errno() {
    auto const code = errno;
    if (code == 0) {
        current_last_error()->set("Unknown error");
        return;
    }
    if (errno == ENOMEM) {
        throw std::bad_alloc();
    }
    auto const* text = std::strerror(code);
    current_last_error()->set(text);
    errno = 0;
}

std::string const& System::take_last_error() {
    return current_last_error()->take();
}

void System::raise_last_error() {
    auto const& message = take_last_error();
    if (message.empty()) {
        return;
    }
    throw std::runtime_error(message.c_str());
}

std::atomic<std::uint32_t>& System::last_error_count() {
    static std::atomic<std::uint32_t> count = 0;
    return count;
}

bool System::initialize(std::vector<std::string> arguments) {
    return initialize_platform(arguments);
}

System::DecimalSeparatorStyle& System::decimal_separator_style() {
    static DecimalSeparatorStyle style = DecimalSeparatorStyle::undetected;
    return style;
}

System::SystemVersion& System::system_version() {
    static SystemVersion version;
    return version;
}

std::uint8_t& System::backing_scale_enabled() {
    static std::uint8_t enabled = 1;
    return enabled;
}

float& System::stored_backing_scale_factor() {
    static float factor = 1.0f;
    return factor;
}

std::array<std::uint8_t, System::translated_key_count>& System::key_translation_keys() {
    static std::array<std::uint8_t, translated_key_count> keys = {};
    return keys;
}

std::array<std::uint8_t, System::translated_key_count>& System::key_translation_scan_codes() {
    static std::array<std::uint8_t, translated_key_count> scan_codes = {};
    return scan_codes;
}

std::uint32_t& System::logical_processor_count() {
    static std::uint32_t count = 1;
    return count;
}

std::uint32_t& System::physical_processor_count() {
    static std::uint32_t count = 1;
    return count;
}

std::uint32_t& System::processor_package_count() {
    static std::uint32_t count = 1;
    return count;
}

std::uint32_t& System::performance_level_count() {
    static std::uint32_t count = 1;
    return count;
}

std::uint32_t& System::cache_line_size() {
    static std::uint32_t size = 0;
    return size;
}

}
