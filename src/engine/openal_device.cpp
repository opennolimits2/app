#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/log_function.hpp"
#include "engine/openal_capabilities.hpp"
#include "engine/openal_functions.hpp"
#include "engine/openal_library.hpp"
#include "engine/sound_layer_impl.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/unicode.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace engine {

struct DeviceRequest {
    std::string const& requested_device;
    std::string const& options;
    OpenAlDeviceFlag flags{};
    std::int32_t frequency = 0;
};

namespace {

constexpr std::int32_t MAXIMUM_STATUS_TEXT_INDEX = 5;

char const* find_requested_device(std::vector<std::string> const& names, DeviceRequest const& request, bool use_all_devices) {
    std::string wanted;
    if (!request.requested_device.empty()) {
        wanted = request.requested_device;
    }
    if (use_all_devices && !request.options.empty()) {
        wanted.append(" on ");
        wanted.append(request.options);
    }
    std::vector<std::string> utf8_names;
    std::string converted;
    char const* selected = nullptr;
    for (std::size_t index = 0; index < names.size(); ++index) {
        auto const* name = names[index].c_str();
        auto const utf8 = is_ascii(name) || is_valid_utf8(name);
        if (utf8) {
            converted.assign(name);
        } else {
            System::mac_roman_to_utf8(name, converted);
        }
        log_detail("Device %d: %s (UTF8: %d)\n", static_cast<std::int32_t>(index), converted.c_str(), utf8 ? 1 : 0);
        utf8_names.push_back(converted);
        if (!wanted.empty() && converted == wanted) {
            selected = name;
        }
    }
    if (selected != nullptr) {
        return selected;
    }
    if (request.requested_device.empty() || !has_flag(request.flags, OpenAlDeviceFlag::rift_audio)) {
        return nullptr;
    }
    log_detail("Requested device not found. Try finding Rift Audio device...\n");
    for (std::size_t index = 0; index < utf8_names.size(); ++index) {
        if (starts_with(utf8_names[index].c_str(), request.requested_device.c_str()) && ends_with(utf8_names[index], "(Rift Audio)") &&
            index < names.size()) {
            log_notice("Found!\n");
            return names[index].c_str();
        }
    }
    log_notice("Not Found!\n");
    return nullptr;
}

bool open_listed_device(std::vector<std::string> const& names, bool use_all_devices, DeviceRequest const& request, std::string& device_name,
                        openal::Device*& device, openal::Context*& context) {
    auto const& functions = OpenAlFunctions::instance();
    auto const& capabilities = OpenAlCapabilities::instance();
    auto const* selected = find_requested_device(names, request, use_all_devices);
    auto const* default_device = functions.alc_get_string(nullptr, openal::ALC_DEFAULT_DEVICE_SPECIFIER);
    if (default_device != nullptr) {
        log_detail("Default device: %s\n", default_device);
    } else {
        leveled_log()(LogLevel::detail, "%s", "No default device!\n");
    }
    auto const* chosen = selected != nullptr ? selected : default_device;
    if (chosen != nullptr) {
        log_detail("Trying to open: %s\n", chosen);
    } else {
        leveled_log()(LogLevel::detail, "%s", "Trying to open NULL device\n");
    }
    device = functions.open_requested_device(capabilities, request, chosen);
    if (device == nullptr) {
        if (default_device != nullptr) {
            log_detail("Cannot open device: '%s'\n", default_device);
        } else {
            leveled_log()(LogLevel::detail, "%s", "Cannot open any device\n");
        }
        return false;
    }
    auto const* opened_name = functions.alc_get_string(device, openal::ALC_DEVICE_SPECIFIER);
    if (opened_name == nullptr) {
        leveled_log()(LogLevel::detail, "%s", "Unknown device opened\n");
        device_name.clear();
    } else {
        device_name.assign(opened_name);
        if (chosen != nullptr && device_name != chosen && (request.requested_device.empty() || request.requested_device != device_name)) {
            log_warning("Requested sound device '%s' could not be opened\n", chosen);
        }
        log_detail("OpenAL device '%s' opened!\n", opened_name);
    }
    auto const quiet = has_flag(request.flags, OpenAlDeviceFlag::quiet);
    if (!quiet) {
        log_detail("ALC_EXTENSIONS (with device):\n%s\n", newline_separated(functions.alc_get_string(device, openal::ALC_EXTENSIONS)).c_str());
    }
    load_device_extensions(device, false);
    auto const attributes = capabilities.context_attributes(request);
    context = functions.alc_create_context(device, attributes.empty() ? nullptr : attributes.data());
    if (context == nullptr) {
        leveled_log()(LogLevel::detail, "%s", "Could not create context!\n");
        return false;
    }
    if (!quiet) {
        leveled_log()(LogLevel::detail, "%s", "Context created!\n");
    }
    if (functions.alc_make_context_current(context) == 0) {
        return false;
    }
    if (!quiet) {
        leveled_log()(LogLevel::detail, "%s", "Make Context current!\n");
    }
    log_detail("AL_VENDOR: %s\n", functions.al_get_string(openal::AL_VENDOR));
    log_detail("AL_RENDERER: %s\n", functions.al_get_string(openal::AL_RENDERER));
    log_detail("AL_VERSION: %s\n", functions.al_get_string(openal::AL_VERSION));
    if (!quiet) {
        log_detail("AL_EXTENSIONS:\n%s\n", newline_separated(functions.al_get_string(openal::AL_EXTENSIONS)).c_str());
    }
    load_buffer_extensions();
    if (capabilities.hrtf && !quiet) {
        std::int32_t enabled = 0;
        functions.alc_get_integers(device, openal::ALC_HRTF_SOFT, 1, &enabled);
        leveled_log()(LogLevel::system, "%s", enabled == 0 ? "HRTF not in use: " : "HRTF in use: ");
        std::int32_t status = 0;
        functions.alc_get_integers(device, openal::ALC_HRTF_STATUS_SOFT, 1, &status);
        auto const* text = static_cast<std::uint32_t>(status) > MAXIMUM_STATUS_TEXT_INDEX ? "because of unknown reason\n" : device_hrtf_status_texts()[status];
        leveled_log()(LogLevel::system, "%s", text);
    }
    return true;
}

}

openal::Device* OpenAlFunctions::open_requested_device(OpenAlCapabilities const& capabilities, DeviceRequest const& request, char const* chosen) const {
    if (!has_flag(request.flags, OpenAlDeviceFlag::loopback)) {
        return alc_open_device(chosen);
    }
    log_detail("ALC_EXTENSIONS (without device):\n%s\n", newline_separated(alc_get_string(nullptr, openal::ALC_EXTENSIONS)).c_str());
    load_device_extensions(nullptr, false);
    if (!capabilities.loopback) {
        log_error("Loopback device not supported\n");
        return nullptr;
    }
    auto* const device = alc_loopback_open_device(chosen);
    if (device != nullptr && !has_flag(request.flags, OpenAlDeviceFlag::quiet)) {
        log_system("44100 stereo int16_t: %d\n",
                   static_cast<std::int32_t>(alc_is_render_format_supported(device, 0xac44, openal::ALC_STEREO_SOFT, openal::ALC_SHORT_SOFT)));
        log_system("48000 stereo int16_t: %d\n",
                   static_cast<std::int32_t>(alc_is_render_format_supported(device, 0xbb80, openal::ALC_STEREO_SOFT, openal::ALC_SHORT_SOFT)));
        log_system("44100 stereo float: %d\n",
                   static_cast<std::int32_t>(alc_is_render_format_supported(device, 0xac44, openal::ALC_STEREO_SOFT, openal::ALC_FLOAT_SOFT)));
        log_system("48000 stereo float: %d\n",
                   static_cast<std::int32_t>(alc_is_render_format_supported(device, 0xbb80, openal::ALC_STEREO_SOFT, openal::ALC_FLOAT_SOFT)));
    }
    return device;
}

std::vector<std::int32_t> OpenAlCapabilities::context_attributes(DeviceRequest const& request) const {
    std::vector<std::int32_t> attributes;
    if (hrtf && has_flag(request.flags, OpenAlDeviceFlag::hrtf_on | OpenAlDeviceFlag::hrtf_off)) {
        attributes.push_back(openal::ALC_HRTF_SOFT);
        attributes.push_back(has_flag(request.flags, OpenAlDeviceFlag::hrtf_off) ? 0 : 1);
    }
    if (loopback && has_flag(request.flags, OpenAlDeviceFlag::loopback)) {
        ASSERT(request.frequency != 0);
        attributes.push_back(openal::ALC_FREQUENCY);
        attributes.push_back(request.frequency);
        attributes.push_back(openal::ALC_FORMAT_CHANNELS_SOFT);
        attributes.push_back(openal::ALC_STEREO_SOFT);
        attributes.push_back(openal::ALC_FORMAT_TYPE_SOFT);
        attributes.push_back(openal::ALC_SHORT_SOFT);
    }
    if (!attributes.empty()) {
        attributes.push_back(0);
    }
    return attributes;
}

char const* const* device_hrtf_status_texts() {
    static constexpr std::array<char const*, 6> TEXTS = {
        "because it is disabled\n",
        "because it was enabled\n",
        "because of unknown reason\n",
        "because it is required\n",
        "because headphones were detected\n",
        "because of unsupported format\n",
    };
    return TEXTS.data();
}

std::string newline_separated(char const* text) {
    std::string separated;
    if (text == nullptr) {
        return separated;
    }
    separated.reserve(std::strlen(text));
    for (; *text != 0; ++text) {
        separated.push_back(*text == ' ' ? '\n' : *text);
    }
    return separated;
}

void load_device_extensions(openal::Device* device, bool skip_soft_extensions) {
    if (!openal_library_loaded()) {
        return;
    }
    auto& functions = OpenAlFunctions::instance();
    auto& capabilities = OpenAlCapabilities::instance();
    if (!capabilities.asa) {
        capabilities.asa = functions.alc_is_extension_present(device, "ALC_EXT_ASA") != 0;
        if (capabilities.asa) {
            functions.asa_get_source = functions.alc_get_proc_address(device, "alcASAGetSource");
            functions.asa_set_source = reinterpret_cast<decltype(functions.asa_set_source)>(functions.alc_get_proc_address(device, "alcASASetSource"));
            functions.asa_get_listener = functions.alc_get_proc_address(device, "alcASAGetListener");
            functions.asa_set_listener =
                reinterpret_cast<decltype(functions.asa_set_listener)>(functions.alc_get_proc_address(device, "alcASASetListener"));
            if (functions.asa_get_source != nullptr && functions.asa_set_source != nullptr && functions.asa_get_listener != nullptr &&
                functions.asa_set_listener != nullptr) {
                leveled_log()(LogLevel::system, "%s", "ALC_EXT_ASA installed.\n");
            } else {
                leveled_log()(LogLevel::system, "%s", "ALC_EXT_ASA failed.\n");
                functions.asa_get_source = nullptr;
                functions.asa_set_source = nullptr;
                functions.asa_get_listener = nullptr;
                functions.asa_set_listener = nullptr;
                capabilities.asa = false;
            }
        }
    }
    if (!capabilities.efx) {
        capabilities.efx = functions.alc_is_extension_present(device, "ALC_EXT_EFX") != 0;
        if (capabilities.efx) {
            functions.alc_get_integers(device, openal::ALC_EFX_MAJOR_VERSION, 1, &capabilities.efx_major_version);
            functions.alc_get_integers(device, openal::ALC_EFX_MINOR_VERSION, 1, &capabilities.efx_minor_version);
            functions.alc_get_integers(device, openal::ALC_MAX_AUXILIARY_SENDS, 1, &capabilities.efx_maximum_auxiliary_sends);
        }
    }
    if (skip_soft_extensions) {
        return;
    }
    if (!capabilities.hrtf) {
        capabilities.hrtf = functions.alc_is_extension_present(device, "ALC_SOFT_HRTF") != 0;
        if (capabilities.hrtf) {
            functions.alc_get_string_integer =
                reinterpret_cast<decltype(functions.alc_get_string_integer)>(functions.alc_get_proc_address(device, "alcGetStringiSOFT"));
            functions.alc_reset_device = reinterpret_cast<decltype(functions.alc_reset_device)>(functions.alc_get_proc_address(device, "alcResetDeviceSOFT"));
            if (functions.alc_get_string_integer != nullptr && functions.alc_reset_device != nullptr) {
                leveled_log()(LogLevel::system, "%s", "ALC_SOFT_HRTF installed.\n");
            } else {
                leveled_log()(LogLevel::system, "%s", "ALC_SOFT_HRTF failed.\n");
                functions.alc_get_string_integer = nullptr;
                functions.alc_reset_device = nullptr;
                capabilities.hrtf = false;
            }
        }
    }
    if (capabilities.loopback) {
        return;
    }
    capabilities.loopback = functions.alc_is_extension_present(device, "ALC_SOFT_loopback") != 0;
    if (!capabilities.loopback) {
        return;
    }
    functions.alc_loopback_open_device =
        reinterpret_cast<decltype(functions.alc_loopback_open_device)>(functions.alc_get_proc_address(device, "alcLoopbackOpenDeviceSOFT"));
    functions.alc_is_render_format_supported =
        reinterpret_cast<decltype(functions.alc_is_render_format_supported)>(functions.alc_get_proc_address(device, "alcIsRenderFormatSupportedSOFT"));
    functions.alc_render_samples = reinterpret_cast<decltype(functions.alc_render_samples)>(functions.alc_get_proc_address(device, "alcRenderSamplesSOFT"));
    if (functions.alc_loopback_open_device != nullptr && functions.alc_is_render_format_supported != nullptr && functions.alc_render_samples != nullptr) {
        leveled_log()(LogLevel::system, "%s", "ALC_SOFT_loopback installed.\n");
        return;
    }
    leveled_log()(LogLevel::system, "%s", "ALC_SOFT_loopback failed.\n");
    functions.alc_loopback_open_device = nullptr;
    functions.alc_is_render_format_supported = nullptr;
    functions.alc_render_samples = nullptr;
    capabilities.loopback = false;
}

void load_buffer_extensions() {
    if (!openal_library_loaded()) {
        return;
    }
    auto& functions = OpenAlFunctions::instance();
    auto& capabilities = OpenAlCapabilities::instance();
    capabilities.static_buffer = functions.al_is_extension_present("AL_EXT_STATIC_BUFFER") != 0;
    if (capabilities.static_buffer) {
        functions.al_buffer_data_static = reinterpret_cast<decltype(functions.al_buffer_data_static)>(functions.al_get_proc_address("alBufferDataStatic"));
        if (functions.al_buffer_data_static != nullptr) {
            leveled_log()(LogLevel::detail, "%s", "AL_EXT_STATIC_BUFFER installed.\n");
        } else {
            leveled_log()(LogLevel::detail, "%s", "AL_EXT_STATIC_BUFFER failed.\n");
            capabilities.static_buffer = false;
        }
    }
    if (!capabilities.efx) {
        return;
    }
    functions.al_gen_auxiliary_effect_slots =
        reinterpret_cast<decltype(functions.al_gen_auxiliary_effect_slots)>(functions.al_get_proc_address("alGenAuxiliaryEffectSlots"));
    functions.al_delete_auxiliary_effect_slots =
        reinterpret_cast<decltype(functions.al_delete_auxiliary_effect_slots)>(functions.al_get_proc_address("alDeleteAuxiliaryEffectSlots"));
    functions.al_is_auxiliary_effect_slot = functions.al_get_proc_address("alIsAuxiliaryEffectSlot");
    functions.al_auxiliary_effect_slot_i =
        reinterpret_cast<decltype(functions.al_auxiliary_effect_slot_i)>(functions.al_get_proc_address("alAuxiliaryEffectSloti"));
    functions.al_auxiliary_effect_slot_iv = functions.al_get_proc_address("alAuxiliaryEffectSlotiv");
    functions.al_auxiliary_effect_slot_f = functions.al_get_proc_address("alAuxiliaryEffectSlotf");
    functions.al_auxiliary_effect_slot_fv = functions.al_get_proc_address("alAuxiliaryEffectSlotfv");
    functions.al_gen_effects = reinterpret_cast<decltype(functions.al_gen_effects)>(functions.al_get_proc_address("alGenEffects"));
    functions.al_delete_effects = reinterpret_cast<decltype(functions.al_delete_effects)>(functions.al_get_proc_address("alDeleteEffects"));
    functions.al_is_effect = functions.al_get_proc_address("alIsEffect");
    functions.al_effect_i = reinterpret_cast<decltype(functions.al_effect_i)>(functions.al_get_proc_address("alEffecti"));
    functions.al_effect_iv = functions.al_get_proc_address("alEffectiv");
    functions.al_effect_f = reinterpret_cast<decltype(functions.al_effect_f)>(functions.al_get_proc_address("alEffectf"));
    functions.al_effect_fv = functions.al_get_proc_address("alEffectfv");
    functions.al_gen_filters = reinterpret_cast<decltype(functions.al_gen_filters)>(functions.al_get_proc_address("alGenFilters"));
    functions.al_delete_filters = reinterpret_cast<decltype(functions.al_delete_filters)>(functions.al_get_proc_address("alDeleteFilters"));
    functions.al_is_filter = functions.al_get_proc_address("alIsFilter");
    functions.al_filter_i = reinterpret_cast<decltype(functions.al_filter_i)>(functions.al_get_proc_address("alFilteri"));
    functions.al_filter_iv = functions.al_get_proc_address("alFilteriv");
    functions.al_filter_f = reinterpret_cast<decltype(functions.al_filter_f)>(functions.al_get_proc_address("alFilterf"));
    functions.al_filter_fv = functions.al_get_proc_address("alFilterfv");
    if (functions.al_gen_auxiliary_effect_slots != nullptr && functions.al_delete_auxiliary_effect_slots != nullptr &&
        functions.al_is_auxiliary_effect_slot != nullptr && functions.al_auxiliary_effect_slot_i != nullptr &&
        functions.al_auxiliary_effect_slot_iv != nullptr && functions.al_auxiliary_effect_slot_f != nullptr &&
        functions.al_auxiliary_effect_slot_fv != nullptr && functions.al_gen_effects != nullptr && functions.al_delete_effects != nullptr &&
        functions.al_is_effect != nullptr && functions.al_effect_i != nullptr && functions.al_effect_iv != nullptr && functions.al_effect_f != nullptr &&
        functions.al_effect_fv != nullptr && functions.al_gen_filters != nullptr && functions.al_delete_filters != nullptr &&
        functions.al_is_filter != nullptr && functions.al_filter_i != nullptr && functions.al_filter_iv != nullptr && functions.al_filter_f != nullptr &&
        functions.al_filter_fv != nullptr) {
        leveled_log()(LogLevel::system, "%s", "ALC_EXT_EFX installed.\n");
        log_system("ALC_EFX_MAJOR_VERSION: %d\n", capabilities.efx_major_version);
        log_system("ALC_EFX_MINOR_VERSION: %d\n", capabilities.efx_minor_version);
        log_system("ALC_MAX_AUXILIARY_SENDS: %d\n", capabilities.efx_maximum_auxiliary_sends);
        return;
    }
    leveled_log()(LogLevel::system, "%s", "ALC_EXT_EFX failed.\n");
    functions.al_gen_auxiliary_effect_slots = nullptr;
    functions.al_delete_auxiliary_effect_slots = nullptr;
    functions.al_is_auxiliary_effect_slot = nullptr;
    functions.al_auxiliary_effect_slot_i = nullptr;
    functions.al_auxiliary_effect_slot_iv = nullptr;
    functions.al_auxiliary_effect_slot_f = nullptr;
    functions.al_auxiliary_effect_slot_fv = nullptr;
    functions.al_gen_effects = nullptr;
    functions.al_delete_effects = nullptr;
    functions.al_is_effect = nullptr;
    functions.al_effect_i = nullptr;
    functions.al_effect_iv = nullptr;
    functions.al_effect_f = nullptr;
    functions.al_effect_fv = nullptr;
    functions.al_gen_filters = nullptr;
    functions.al_delete_filters = nullptr;
    functions.al_is_filter = nullptr;
    functions.al_filter_i = nullptr;
    functions.al_filter_iv = nullptr;
    functions.al_filter_f = nullptr;
    functions.al_filter_fv = nullptr;
    capabilities.efx = false;
    capabilities.efx_major_version = 0;
    capabilities.efx_minor_version = 0;
    capabilities.efx_maximum_auxiliary_sends = 0;
}

bool create_sound_device(std::string const& requested_device, std::string const& options, FilePath const& path, OpenAlDeviceFlag const& device_options,
                         std::int32_t frequency, std::string& device_name, openal::Device*& device, openal::Context*& context) {
    FilePath previous_directory;
    auto const flags = device_options;
    device_name.clear();
    device = nullptr;
    context = nullptr;
    if (openal_library_loaded()) {
        release_openal_library();
    }
    if (!has_flag(flags, OpenAlDeviceFlag::use_internal_library)) {
        load_openal_library(path, 0, 0);
    } else {
        FilePath internal_path;
        load_openal_library(internal_path, 0, 1);
    }
    if (!openal_library_loaded()) {
        return OpenAlFunctions::instance().close_failed_device(device, context);
    }
    if (!openal_library_path().text.empty()) {
        System::get_current_directory(previous_directory);
        System::change_directory(openal_library_path());
    }
    auto opened = false;
    {
        std::vector<std::string> names;
        auto can_enumerate_all = false;
        auto const use_all_devices = !options.empty() || has_flag(flags, OpenAlDeviceFlag::enumerate_all);
        if (OpenAlFunctions::instance().list_device_names(names, use_all_devices, can_enumerate_all)) {
            if (names.empty()) {
                leveled_log()(LogLevel::detail, "%s", "No devices found\n");
            } else {
                opened = open_listed_device(names, use_all_devices,
                                            {.requested_device = requested_device, .options = options, .flags = flags, .frequency = frequency},
                                            device_name, device, context);
            }
        }
    }
    if (!previous_directory.text.empty()) {
        System::change_directory(previous_directory);
    }
    return opened || OpenAlFunctions::instance().close_failed_device(device, context);
}

}
