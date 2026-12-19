#include "engine/sdl/sdl_native.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"

#include <SDL3/SDL.h>
#include <cstdint>
#include <string>

#include <cstddef>

namespace engine {

namespace {

enum class HardwareInformation : std::int32_t {
    machine = 1,
    model = 2,
};

constexpr std::int32_t MINIMUM_REQUIRED_VERSION = 110000;

void append_hardware_line(std::string& text, char const* label, HardwareInformation type, std::string& value) {
    auto const names = engine::sdl::probe_system_names();
    if (!names.has_value()) {
        return;
    }
    if (type == HardwareInformation::machine) {
        value.assign(names->machine);
    } else {
        value.assign(SDL_GetPlatform());
    }
    text.append(label);
    text.append(value);
    text.push_back('\n');
}

}

void System::get_system_information(std::string& text) {
    std::string value;
    text.clear();
    auto const names = engine::sdl::probe_system_names().value_or(engine::sdl::SystemNames{});
    text.append("System Architecture: ");
    text.append(names.machine);
    text.push_back('\n');
    append_hardware_line(text, "Machine: ", HardwareInformation::machine, value);
    append_hardware_line(text, "Model: ", HardwareInformation::model, value);
    engine::format_text(value, "RAM: %d MB\n", SDL_GetSystemRAM());
    text.append(value);
    engine::format_text(value, "%s %s\n", names.system.c_str(), names.release.c_str());
    text.append(value);
    text.append(names.version);
    text.push_back('\n');
    engine::format_text(value, "MinRequired Version: %d\n", MINIMUM_REQUIRED_VERSION);
    text.append(value);
    engine::format_text(value, "Number of performance levels: %d\n", engine::System::performance_level_count());
    text.append(value);
}

}
