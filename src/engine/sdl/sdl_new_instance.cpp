#include "engine/system.hpp"
#include "engine/utf8_path.hpp"

#include <SDL3/SDL.h>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <libproc.h>
#include <unistd.h>
#endif

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace engine {

std::filesystem::path System::executable_path() {
#if defined(_WIN32)
    std::wstring path(MAX_PATH, L'\0');
    while (true) {
        auto const length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0) {
            return {};
        }
        if (length < path.size()) {
            path.resize(length);
            return path;
        }
        path.resize(path.size() * 2);
    }
#elif defined(__APPLE__)
    std::array<char, PROC_PIDPATHINFO_MAXSIZE> path{};
    auto const length = proc_pidpath(getpid(), path.data(), static_cast<std::uint32_t>(path.size()));
    if (length <= 0) {
        return {};
    }
    return utf8_path(std::string_view(path.data(), static_cast<std::size_t>(length)));
#else
    std::error_code error;
    return std::filesystem::read_symlink("/proc/self/exe", error);
#endif
}

bool System::start_new_instance(std::vector<std::string> const& arguments) {
    auto const executable = utf8_text(executable_path());
    if (executable.empty()) {
        set_last_error("Cannot determine the application executable");
        return false;
    }
    std::vector<char const*> command_line{executable.c_str()};
    for (auto const& argument : arguments) {
        command_line.push_back(argument.c_str());
    }
    command_line.push_back(nullptr);
    auto const properties = SDL_CreateProperties();
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, command_line.data());
    auto* const process = SDL_CreateProcessWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (process == nullptr) {
        set_last_error(SDL_GetError());
        return false;
    }
    SDL_DestroyProcess(process);
    return true;
}

}
