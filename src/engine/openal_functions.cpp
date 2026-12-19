#include "engine/openal_functions.hpp"

#include "engine/console_front_end.hpp"
#include "engine/file_path.hpp"
#include "engine/log_function.hpp"
#include "engine/openal_capabilities.hpp"
#include "engine/openal/openal.hpp"
#include "engine/openal_library.hpp"
#include "engine/sound_layer_impl.hpp"
#include "engine/system.hpp"

#include <array>
#include <cinttypes>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
void OpenAlFunctions::set_asa_source(openal::ALuint property, openal::ALuint source, float value) const {
    asa_set_source(property, source, &value, sizeof(value));
}

void OpenAlFunctions::set_asa_listener(openal::ALuint property, std::int32_t value) const {
    asa_set_listener(property, &value, sizeof(value));
}

bool OpenAlFunctions::close_failed_device(openal::Device*& device, openal::Context*& context) const {
    if (context != nullptr) {
        alc_make_context_current(nullptr);
        alc_destroy_context(context);
        context = nullptr;
    }
    if (device != nullptr) {
        alc_close_device(device);
        device = nullptr;
    }
    return false;
}

bool OpenAlFunctions::list_device_names(std::vector<std::string>& names, bool all_devices, bool& can_enumerate_all) const {
    names.clear();
    can_enumerate_all = false;
    if (!openal_library_loaded()) {
        return !names.empty();
    }
    std::array<std::int32_t, 4> version{};
    alc_get_integers(nullptr, openal::ALC_MAJOR_VERSION, 4, version.data());
    auto const major = version[0];
    version = {};
    alc_get_integers(nullptr, openal::ALC_MINOR_VERSION, 4, version.data());
    auto const at_least_one_point_one = major > 1 || (major == 1 && version[0] > 0);
    if (!at_least_one_point_one && alc_is_extension_present(nullptr, "ALC_ENUMERATION_EXT") == 0) {
        return !names.empty();
    }
    auto const all_extension = alc_is_extension_present(nullptr, "ALC_ENUMERATE_ALL_EXT");
    can_enumerate_all = all_extension != 0;
    auto const* list = all_devices && all_extension != 0 ? alc_get_string(nullptr, openal::ALC_ALL_DEVICES_SPECIFIER)
                                                         : alc_get_string(nullptr, openal::ALC_DEVICE_SPECIFIER);
    if (list == nullptr) {
        return !names.empty();
    }
    if (*list == 0) {
        return !names.empty();
    }
    std::string name;
    do {
        name.clear();
        for (; *list != 0; ++list) {
            name.push_back(*list);
        }
        names.push_back(name);
        ++list;
    } while (*list != 0);
    return !names.empty();
}

OpenAlFunctions& OpenAlFunctions::instance() {
    static OpenAlFunctions functions;
    return functions;
}

bool OpenAlFunctions::check_al_error(char const* function_name) const {
    auto const error = al_get_error();
    if (error == openal::AL_NO_ERROR) {
        return false;
    }
    log_at_level(LogLevel::warning)("SoundLayer: AL Error detected '%s'\n", engine::openal::al_error_text(error));
    if (function_name != nullptr) {
        log_at_level(LogLevel::warning)("Last function: '%s'\n", function_name);
    }
    return true;
}

namespace {
char const* deletion_error_text(openal::ALenum error) {
    switch (error) {
    case openal::AL_INVALID_NAME:
        return "invalid name";
    case openal::AL_OUT_OF_MEMORY:
        return "out of memory";
    case openal::AL_INVALID_VALUE:
        return "invalid value";
    default:
        return "unknown error";
    }
}
}

void OpenAlFunctions::delete_al_buffer(openal::ALuint name, bool static_data) const {
    if (static_data) {
        al_buffer_data(name, openal::AL_FORMAT_MONO8, nullptr, 0, 0);
        check_al_error("alBufferData");
    }
    al_get_error();
    al_delete_buffers(1, &name);
    auto error = al_get_error();
    if (error != openal::AL_INVALID_OPERATION) {
        return;
    }
    for (std::uint32_t attempt = 1; attempt <= 10u; ++attempt) {
        if (al_is_buffer(name) == 0) {
            return;
        }
        System::sleep(attempt);
        al_delete_buffers(1, &name);
        error = al_get_error();
        if (error == openal::AL_INVALID_OPERATION) {
            continue;
        }
        if (error != openal::AL_NO_ERROR) {
            log_warning("alDeleteBuffers Workaround: failed with %s\n", deletion_error_text(error));
        }
        return;
    }
    log_warning("alDeleteBuffers Workaround: completely failed!\n");
}
}
