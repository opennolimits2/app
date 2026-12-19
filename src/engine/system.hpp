#pragma once

#include "engine/flags.hpp"
#include "engine/key_code.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <string>
#include <vector>

namespace engine {

template <typename Object>
class IntrusivePointer;

struct DateTime;
struct File;
struct FileFind;
struct FilePath;
struct FilePermission;
struct LastError;

enum class FileFindType : std::uint8_t;

using FileFindReference = IntrusivePointer<FileFind>;

enum class SpecialDirectory : std::int32_t {
    application_data = 0,
    documents = 1,
    desktop = 2,
    downloads = 3,
    cache = 4,
    home = 5,
};

enum class ProcessorInformation : std::uint32_t {
    logical_processor_count = 0,
    physical_processor_count = 1,
    processor_package_count = 2,
    has_performance_levels = 3,
    cache_line_size = 4,
};

struct System {
    enum class DecimalSeparatorStyle : std::int32_t {
        undetected = -1,
        point = 0,
        comma = 1,
    };

    enum class MessageBoxStyle : std::int32_t {
        informational = 0x1,
        warning = 0x4,
        critical = 0x8,
        ok = 0x10,
        yes_no = 0x20,
        yes_no_cancel = 0x40,
    };

    enum class MessageBoxResult : std::int32_t {
        ok = 0,
        cancel = 1,
        yes = 2,
        no = 3,
    };

    static constexpr std::size_t translated_key_count = 0x7f;

    static inline std::array<std::uint32_t, translated_key_count> key_layout_characters{};

    System() = delete;

    static bool initialize(std::vector<std::string> arguments);
    static void deinitialize_platform();
    static void locate_application(FilePath& application_directory, FilePath& executable_directory);

    static void sleep(std::uint32_t milliseconds);
    static std::uint64_t milliseconds();
    static std::uint64_t profiling_clock_nanoseconds();
    static std::uint64_t nanoseconds_to_microseconds(std::uint64_t nanoseconds);
    static void pause_instruction();
    static void current_local_time(std::time_t const* time, std::tm* local, float* utc_offset_hours, bool* daylight_saving);
    static void get_system_information(std::string& text);
    static bool thread_stack_bounds(std::uint64_t* base, std::uint64_t* size);
    static std::uint32_t processor_information(ProcessorInformation which);
    static std::uint32_t& performance_level_count();

    static bool clipboard_text(std::string* text);
    static void set_clipboard_text(char const* text);
    static KeyCode shortcut_modifier_key();
    static KeyCode multi_select_modifier_key();
    static std::int32_t delete_key();
    static std::array<std::uint8_t, translated_key_count>& key_translation_keys();
    static std::array<std::uint8_t, translated_key_count>& key_translation_scan_codes();

    static DecimalSeparatorStyle& decimal_separator_style();
    static std::uint8_t& backing_scale_enabled();
    static float& stored_backing_scale_factor();
    static float& display_scale_factor();
    static bool lcd_font_smoothing_supported();
    static bool dark_theme_active();

    static MessageBoxResult show_message_box(MessageBoxStyle style, char const* title, char const* message);
    static bool shell_execute(FilePath const& path, std::vector<std::string> const& arguments);
    static bool start_new_instance(std::vector<std::string> const& arguments);
    static std::string take_environment_variable(char const* name);
    static bool get_parent_process_path(std::string& path);
    static void mac_roman_to_utf8(char const* text, std::string& converted);
    static bool get_user_name(std::string& name);

    static void get_current_directory(FilePath& directory);
    static bool change_directory(FilePath const& directory);
    static void get_temporary_directory(FilePath& directory);
    static void get_special_directory(SpecialDirectory type, FilePath& directory, bool* created);
    static bool is_absolute_path_text(char const* text);
    static bool is_valid_relative_path_text(char const* text);
    static FileFindReference find_files(FilePath const& directory, char const* pattern, bool case_insensitive);
    static bool path_exists(FilePath const& path);
    static bool file_system_case_sensitive();
    static bool paths_on_same_volume(FilePath const& first, FilePath const& second);
    static bool path_is_directory(FilePath const& path);
    static std::int64_t free_disk_space(FilePath const& path);
    static FilePermission get_file_permission(FilePath const& path);
    static bool get_modification_time(FilePath const& path, DateTime& time);
    static std::int64_t file_size(FilePath const& path);
    static bool remove_file(FilePath const& path);
    static bool remove_directory(FilePath const& path, bool remove_files, bool remove_subdirectories);
    static bool rename_file(FilePath const& source, FilePath const& destination);
    static bool create_directory(FilePath const& path);
    static IntrusivePointer<File> create_temporary_file();

    static LastError* current_last_error();
    static void set_last_error(char const* message);
    static void set_last_error_from_errno();
    static std::string const& take_last_error();
    static void raise_last_error();

private:
    struct SystemVersion {
        std::uint16_t major = 0;
        std::uint16_t minor = 0;
        std::uint16_t patch = 0;
    };

    static bool initialize_platform(std::vector<std::string> const& arguments);
    static void initialize_key_translation();
    static std::uint32_t translate_key_code(std::uint16_t key_code);
    static SystemVersion& system_version();
    static std::uint32_t& logical_processor_count();
    static std::uint32_t& physical_processor_count();
    static std::uint32_t& processor_package_count();
    static std::uint32_t& cache_line_size();
    static void yield_thread();
    static std::atomic<std::uint32_t>& last_error_count();

    static bool is_separator(char character);
    static bool is_ascii_letter(char character);
    static bool is_forbidden_name_character(char character);
    static bool is_locator(FilePath const& path);
    static std::filesystem::path temporary_directory();
    static std::FILE* open_unique_file(std::string& name);

    static std::string file_url(std::string const& path);
    static void append_found(FileFindReference& result, FileFind*& first, FileFindReference& last, FileFind* found);
    static bool is_hidden_name(std::string const& name, FileFindType type);
    static void append_drives(FileFindReference& result, FileFind*& first, FileFindReference& last);
    static std::string root_component(FilePath const& path);

    static std::filesystem::path executable_path();
    static std::filesystem::path native_directory(char const* text);
    static std::filesystem::path home_directory();
    static bool directory_exists(std::filesystem::path const& path);
    static std::filesystem::path application_data_path();
    static std::filesystem::path cache_path();
    static std::filesystem::path visible_directory(char const* configured_folder, char const* fallback_name);
    static void assign_user_directory(std::filesystem::path const& path, FilePath& directory, bool* created);
    static void assign_visible_directory(char const* configured_folder, char const* fallback_name, FilePath& directory);
};

}

template <>
inline constexpr bool is_flag_enum<engine::System::MessageBoxStyle> = true;
