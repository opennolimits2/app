#include "engine/sdl/sdl_native.hpp"

#include "engine/date_time.hpp"
#include "engine/engine_init_parameters.hpp"
#include "engine/file_find.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "engine/system.hpp"
#include "engine/unicode_normalization.hpp"
#include "engine/utf8_path.hpp"
#include "engine/wildcard.hpp"

#include <cstdio>
#include <sys/stat.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace engine {

std::string System::file_url(std::string const& path) {
    std::string url = path.starts_with('/') ? "file://" : "file:///";
    for (auto const character : path) {
        auto const code = static_cast<unsigned char>(character);
        if (std::isalnum(code) != 0 || std::strchr("-._~/:", character) != nullptr) {
            url.push_back(character);
            continue;
        }
        url.push_back('%');
        url.push_back("0123456789ABCDEF"[code >> 4]);
        url.push_back("0123456789ABCDEF"[code & 0xf]);
    }
    return url;
}

void System::append_found(FileFindReference& result, FileFind*& first, FileFindReference& last, FileFind* found) {
    if (first != nullptr) {
        last->set_next(found);
    } else {
        result = FileFindReference::retained(found);
        first = found;
    }
    last.reset(found);
}

bool System::is_hidden_name(std::string const& name, FileFindType type) {
    if (name.size() < 2 || name[0] != '.') {
        return false;
    }
    return name[1] != '.' || type != FileFindType::directory;
}

void System::append_drives(FileFindReference& result, FileFind*& first, FileFindReference& last) {
    for (auto letter = 'A'; letter <= 'Z'; ++letter) {
        std::string const drive = {letter, ':'};
        auto const root = utf8_path(drive + "/");
        std::error_code error;
        if (!std::filesystem::exists(root, error)) {
            continue;
        }
        FilePath path;
        path.set_native_text(root);
        auto* const found = new FileFind(FileFindType::volume, path.text, path.text, {});
        found->set_link_name(drive.c_str());
        append_found(result, first, last, found);
    }
}

std::string System::root_component(FilePath const& path) {
    if (!path.text.starts_with('/')) {
        return {};
    }
    auto component = path.text.substr(1, path.text.find('/', 1) - 1);
    std::transform(component.begin(), component.end(), component.begin(),
                   [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
    return component;
}

std::uint64_t System::milliseconds() {
    auto const elapsed = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
}

bool System::thread_stack_bounds(std::uint64_t* base, std::uint64_t* size) {
    *base = 0;
    *size = 0;
    return false;
}

bool System::clipboard_text(std::string* text) {
    std::unique_ptr<char, decltype(&SDL_free)> const content(SDL_GetClipboardText(), &SDL_free);
    auto const has_text = content != nullptr && content.get()[0] != '\0';
    if (text == nullptr) {
        return has_text;
    }
    text->clear();
    if (content != nullptr) {
        text->assign(content.get());
    }
    return !text->empty();
}

void System::set_clipboard_text(char const* text) {
    SDL_SetClipboardText(text);
}

bool System::dark_theme_active() {
    return SDL_GetSystemTheme() != SDL_SYSTEM_THEME_LIGHT;
}

FileFindReference System::find_files(FilePath const& directory, char const* pattern, bool case_insensitive) {
    FileFindReference result;
    FileFind* first = nullptr;
    FileFindReference last;
    if (directory.text == "/" && platform_has_root_names()) {
        append_drives(result, first, last);
        return result;
    }
    std::error_code error;
    std::filesystem::directory_iterator entry(directory.native_path(), error);
    if (error) {
        return result;
    }
    FilePath path;
    FilePath name;
    for (; !error && entry != std::filesystem::directory_iterator(); entry.increment(error)) {
        auto const text = normalized_nfc(utf8_text(entry->path().filename()));
        if (!wildcard_match(text.c_str(), pattern, case_insensitive)) {
            continue;
        }
        name.assign_string(text);
        path.assign(directory);
        path.append_path(name);
        std::error_code status_error;
        auto const status = std::filesystem::status(entry->path(), status_error);
        if (status_error) {
            continue;
        }
        auto const is_directory = std::filesystem::is_directory(status);
        auto* const found = new FileFind(is_directory ? FileFindType::directory : FileFindType::file, name.text, path.text, {});
        if (is_directory) {
            found->set_link_name(name.text.c_str());
        }
        if (is_hidden_name(name.text, found->type)) {
            found->hidden = true;
        }
        if (!is_directory && !std::fstream(entry->path(), std::ios::in | std::ios::out).is_open()) {
            found->write_protected = true;
        }
        append_found(result, first, last, found);
    }
    return result;
}

bool System::file_system_case_sensitive() {
#if defined(__APPLE__) || defined(_WIN32)
    return false;
#else
    return true;
#endif
}

bool System::paths_on_same_volume(FilePath const& first, FilePath const& second) {
    if (platform_has_root_names()) {
        auto const first_root = root_component(first);
        return !first_root.empty() && first_root == root_component(second);
    }
    std::string first_native;
    std::string second_native;
    first.get_native_text(first_native);
    second.get_native_text(second_native);
    struct stat first_status;
    struct stat second_status;
    if (stat(first_native.c_str(), &first_status) != 0 || stat(second_native.c_str(), &second_status) != 0) {
        return true;
    }
    return first_status.st_dev == second_status.st_dev;
}

bool System::get_modification_time(FilePath const& path, DateTime& time) {
    std::string native;
    path.get_native_text(native);
    SDL_PathInfo information;
    if (!SDL_GetPathInfo(native.c_str(), &information)) {
        return false;
    }
    SDL_DateTime local = {};
    SDL_TimeToDateTime(information.modify_time, &local, true);
    time.set_year(static_cast<std::uint32_t>(local.year));
    time.set_month(static_cast<std::uint32_t>(local.month));
    time.set_day(static_cast<std::uint32_t>(local.day));
    time.set_hour(static_cast<std::uint32_t>(local.hour));
    time.set_minute(static_cast<std::uint32_t>(local.minute));
    time.set_second(static_cast<std::uint32_t>(local.second));
    return true;
}

std::int64_t System::free_disk_space(FilePath const& path) {
    std::error_code error;
    auto const space = std::filesystem::space(path.native_path(), error);
    if (error) {
        return std::numeric_limits<std::int64_t>::max();
    }
    return static_cast<std::int64_t>(space.available);
}

bool System::create_directory(FilePath const& path) {
    std::error_code error;
    if (std::filesystem::create_directory(path.native_path(), error)) {
        return true;
    }
    if (!error) {
        error = std::make_error_code(std::errc::file_exists);
    }
    set_last_error(error.message().c_str());
    return false;
}

System::MessageBoxResult System::show_message_box(MessageBoxStyle style, char const* title, char const* message) {
    std::array<SDL_MessageBoxButtonData, 3> buttons = {{
        {.flags = SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, .buttonID = 0, .text = "OK"},
        {.flags = 0, .buttonID = 1, .text = ""},
        {.flags = SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, .buttonID = 2, .text = ""},
    }};
    int button_count = 1;
    auto first_button_result = MessageBoxResult::ok;
    if (has_flag(style, MessageBoxStyle::yes_no)) {
        buttons[0].text = "YES";
        buttons[1].text = "No";
        button_count = 2;
        first_button_result = MessageBoxResult::yes;
    } else if (has_flag(style, MessageBoxStyle::yes_no_cancel)) {
        buttons[0].text = "YES";
        buttons[1].text = "NO";
        buttons[2].text = "Cancel";
        button_count = 3;
        first_button_result = MessageBoxResult::yes;
    }
    std::uint32_t box_flags = SDL_MESSAGEBOX_INFORMATION;
    if (has_flag(style, MessageBoxStyle::warning)) {
        box_flags = SDL_MESSAGEBOX_WARNING;
    } else if (has_flag(style, MessageBoxStyle::critical)) {
        box_flags = SDL_MESSAGEBOX_ERROR;
    }
    SDL_MessageBoxData const data = {.flags = box_flags,
                                     .window = nullptr,
                                     .title = title,
                                     .message = message,
                                     .numbuttons = button_count,
                                     .buttons = buttons.data(),
                                     .colorScheme = nullptr};
    int pressed = -1;
    if (!SDL_ShowMessageBox(&data, &pressed)) {
        std::fprintf(stderr, "%s: %s\n", title, message);
        return MessageBoxResult::cancel;
    }
    if (pressed == 0) {
        return first_button_result;
    }
    if (pressed == 1) {
        return MessageBoxResult::no;
    }
    return MessageBoxResult::cancel;
}

bool System::shell_execute(FilePath const& path, std::vector<std::string> const& arguments) {
    if (!arguments.empty()) {
        log_warning("Internal Warning: shellExecute with arguments not implemented yet\n");
    }
    return SDL_OpenURL(file_url(generic_utf8_text(path.native_path())).c_str());
}

std::string System::take_environment_variable(char const* name) {
    auto const* const value = std::getenv(name);
    if (value == nullptr) {
        return {};
    }
    std::string taken = value;
    SDL_unsetenv_unsafe(name);
    return taken;
}

void System::locate_application(FilePath& application_directory, FilePath& executable_directory) {
    application_directory.clear();
    executable_directory.clear();
    auto const* const base = SDL_GetBasePath();
    if (base == nullptr) {
        return;
    }
    executable_directory.set_native_text(utf8_path(base));
    if (executable_directory.component_count() > 1) {
        application_directory.assign(executable_directory);
        application_directory.reduce_to_directory();
    }
}

std::filesystem::path System::native_directory(char const* text) {
    if (text == nullptr || *text == '\0') {
        return {};
    }
    return utf8_path(text);
}

std::filesystem::path System::home_directory() {
    return native_directory(SDL_GetUserFolder(SDL_FOLDER_HOME));
}

bool System::directory_exists(std::filesystem::path const& path) {
    std::error_code error;
    return !path.empty() && std::filesystem::is_directory(path, error);
}

std::filesystem::path System::application_data_path() {
    std::unique_ptr<char, decltype(&SDL_free)> const path(SDL_GetPrefPath(nullptr, EngineInitParameters::instance().application_identifier.c_str()), &SDL_free);
    if (path == nullptr) {
        return {};
    }
    return utf8_path(path.get()).parent_path().parent_path();
}

std::filesystem::path System::cache_path() {
    if (auto const local_application_data = native_directory(std::getenv("LOCALAPPDATA")); !local_application_data.empty()) {
        return local_application_data;
    }
    auto const home = home_directory();
    if (home.empty()) {
        return {};
    }
    if (auto const library_caches = home / "Library" / "Caches"; directory_exists(library_caches)) {
        return library_caches;
    }
    if (auto const configured = native_directory(std::getenv("XDG_CACHE_HOME")); !configured.empty()) {
        return configured;
    }
    return home / ".cache";
}

std::filesystem::path System::visible_directory(char const* configured_folder, char const* fallback_name) {
    if (auto const configured = native_directory(configured_folder); directory_exists(configured)) {
        return configured;
    }
    auto const home = home_directory();
    if (home.empty()) {
        return {};
    }
    auto const path = home / fallback_name;
    return directory_exists(path) ? path : std::filesystem::path();
}

void System::assign_user_directory(std::filesystem::path const& path, FilePath& directory, bool* created) {
    if (!path.empty()) {
        directory.set_native_text(path);
        return;
    }
    if (created != nullptr) {
        *created = true;
    }
}

void System::assign_visible_directory(char const* configured_folder, char const* fallback_name, FilePath& directory) {
    if (auto const path = visible_directory(configured_folder, fallback_name); !path.empty()) {
        directory.set_native_text(path);
        return;
    }
    if (auto const home = home_directory(); !home.empty()) {
        directory.set_native_text(home);
    }
}

void System::get_special_directory(SpecialDirectory type, FilePath& directory, bool* created) {
    if (created != nullptr) {
        *created = false;
    }
    directory.clear();
    switch (type) {
    case SpecialDirectory::application_data:
        assign_user_directory(application_data_path(), directory, created);
        return;
    case SpecialDirectory::documents:
        assign_visible_directory(SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS), "Documents", directory);
        return;
    case SpecialDirectory::desktop:
        assign_visible_directory(SDL_GetUserFolder(SDL_FOLDER_DESKTOP), "Desktop", directory);
        return;
    case SpecialDirectory::downloads: {
        auto const path = visible_directory(SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS), "Downloads");
        if (!path.empty()) {
            directory.set_native_text(path);
        }
        return;
    }
    case SpecialDirectory::cache:
        assign_user_directory(cache_path(), directory, created);
        return;
    case SpecialDirectory::home:
        if (auto const home = home_directory(); !home.empty()) {
            directory.set_native_text(home);
        }
        return;
    }
}

std::uint64_t System::profiling_clock_nanoseconds() {
    auto const elapsed = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
}

void System::pause_instruction() {
    SDL_CPUPauseInstruction();
}

}

namespace engine::gui {

bool open_url(char const* url) {
    SDL_OpenURL(url);
    return true;
}

}
