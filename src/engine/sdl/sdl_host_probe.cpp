#include "engine/sdl/sdl_native.hpp"

#include <array>
#include <optional>

#if defined(__APPLE__)
#include <sys/sysctl.h>
#elif defined(_WIN32)
#include <windows.h>
#endif

#if defined(__APPLE__) || defined(__linux__)
#include <sys/utsname.h>
#endif

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#if defined(__linux__)
#include <filesystem>
#include <fstream>
#include <set>
#include <system_error>
#include <utility>
#endif

#if defined(_WIN32)
#include <vector>
#endif

namespace engine::sdl {

namespace {

#if defined(__APPLE__) || defined(__linux__)

SystemVersionNumbers parse_version_numbers(std::string_view text) {
    SystemVersionNumbers version;
    std::array<std::uint16_t*, 3> const parts = {&version.major, &version.minor, &version.patch};
    auto const* cursor = text.data();
    auto const* const end = text.data() + text.size();
    for (auto* const part : parts) {
        auto const result = std::from_chars(cursor, end, *part);
        if (result.ec != std::errc{}) {
            break;
        }
        cursor = result.ptr;
        if (cursor == end || *cursor != '.') {
            break;
        }
        ++cursor;
    }
    return version;
}

#endif

#if defined(__APPLE__)

std::uint32_t queried_count(char const* name) {
    std::uint32_t value = 0;
    std::size_t size = sizeof(value);
    return sysctlbyname(name, &value, &size, nullptr, 0) == 0 ? value : 1;
}

#endif

#if defined(__linux__)


std::int64_t read_topology_value(std::filesystem::path const& file) {
    std::ifstream stream(file);
    std::int64_t value = -1;
    stream >> value;
    return value;
}

SystemVersionNumbers release_file_version() {
    std::ifstream stream{std::string("/etc/os-release")};
    std::string line;
    while (std::getline(stream, line)) {
        constexpr std::string_view key = "VERSION_ID=";
        if (!line.starts_with(key)) {
            continue;
        }
        auto value = line.substr(key.size());
        std::erase(value, '"');
        return parse_version_numbers(value);
    }
    return {};
}

#endif

}

ProcessorCounts probe_processor_counts() {
#if defined(__APPLE__)
    return {.physical = queried_count("hw.physicalcpu"), .packages = queried_count("hw.packages")};
#elif defined(__linux__)
    std::set<std::pair<std::int64_t, std::int64_t>> cores;
    std::set<std::int64_t> packages;
    std::error_code error;
    for (auto const& entry : std::filesystem::directory_iterator(std::string("/sys/devices/system/cpu"), error)) {
        auto const name = entry.path().filename().string();
        constexpr std::string_view prefix = "cpu";
        if (!name.starts_with(prefix) || name.size() == prefix.size() || name.find_first_not_of("0123456789", prefix.size()) != std::string::npos) {
            continue;
        }
        auto const package = read_topology_value(entry.path() / "topology" / "physical_package_id");
        auto const core = read_topology_value(entry.path() / "topology" / "core_id");
        if (package < 0 || core < 0) {
            continue;
        }
        cores.emplace(package, core);
        packages.insert(package);
    }
    if (cores.empty()) {
        return {.physical = 1, .packages = 1};
    }
    return {.physical = static_cast<std::uint32_t>(cores.size()), .packages = static_cast<std::uint32_t>(packages.size())};
#elif defined(_WIN32)
    DWORD length = 0;
    GetLogicalProcessorInformation(nullptr, &length);
    std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> records(length / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
    if (records.empty() || !GetLogicalProcessorInformation(records.data(), &length)) {
        return {.physical = 1, .packages = 1};
    }
    ProcessorCounts counts = {.physical = 0, .packages = 0};
    for (auto const& record : records) {
        counts.physical += record.Relationship == RelationProcessorCore ? 1 : 0;
        counts.packages += record.Relationship == RelationProcessorPackage ? 1 : 0;
    }
    return {.physical = counts.physical > 0 ? counts.physical : 1, .packages = counts.packages > 0 ? counts.packages : 1};
#else
    return {.physical = 1, .packages = 1};
#endif
}

SystemVersionNumbers probe_system_version() {
#if defined(__APPLE__)
    std::array<char, 64> buffer = {};
    std::size_t size = buffer.size() - 1;
    if (sysctlbyname("kern.osproductversion", buffer.data(), &size, nullptr, 0) != 0) {
        return {};
    }
    return parse_version_numbers(buffer.data());
#elif defined(__linux__)
    auto const release = release_file_version();
    if (release.major != 0) {
        return release;
    }
    utsname names;
    if (uname(&names) != 0) {
        return {};
    }
    return parse_version_numbers(names.release);
#elif defined(_WIN32)
    using QueryVersion = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
    auto* const library = GetModuleHandleW(L"ntdll.dll");
    auto const query = library == nullptr ? nullptr : reinterpret_cast<QueryVersion>(GetProcAddress(library, "RtlGetVersion"));
    RTL_OSVERSIONINFOW information = {};
    information.dwOSVersionInfoSize = sizeof(information);
    if (query == nullptr || query(&information) != 0) {
        return {};
    }
    return {.major = static_cast<std::uint16_t>(information.dwMajorVersion),
            .minor = static_cast<std::uint16_t>(information.dwMinorVersion),
            .patch = static_cast<std::uint16_t>(information.dwBuildNumber)};
#else
    return {};
#endif
}

std::optional<SystemNames> probe_system_names() {
#if defined(__APPLE__) || defined(__linux__)
    utsname names;
    if (uname(&names) != 0) {
        return std::nullopt;
    }
    return SystemNames{.machine = names.machine, .system = names.sysname, .release = names.release, .version = names.version};
#elif defined(_WIN32)
    USHORT process_machine = 0;
    USHORT native_machine = 0;
    if (IsWow64Process2(GetCurrentProcess(), &process_machine, &native_machine) == 0) {
        return std::nullopt;
    }
    auto machine = std::string("x86");
    if (native_machine == IMAGE_FILE_MACHINE_ARM64) {
        machine = "arm64";
    } else if (native_machine == IMAGE_FILE_MACHINE_AMD64) {
        machine = "x86_64";
    }
    auto const version = probe_system_version();
    return SystemNames{.machine = machine,
                       .system = "Windows",
                       .release = std::to_string(version.major) + "." + std::to_string(version.minor) + "." + std::to_string(version.patch),
                       .version = {}};
#else
    return std::nullopt;
#endif
}

}
