#include "engine/openal/internal_functions.hpp"

#include "engine/internal_openal_device.hpp"
#include "engine/internal_openal_implementation.hpp"
#include "engine/log_function.hpp"
#include "engine/openal_library.hpp"

#include <array>
#include <cstdint>

namespace engine::openal {

namespace {

ALenum intern_alc_error_code{};

}

std::array<char const*, 4> const& intern_string_table() {
    static constexpr std::array<char const*, 4> STRINGS = {"Intern Vendor", "1.1", "Intern Renderer", ""};
    return STRINGS;
}

void report_unimplemented_function(char const* name) {
    log_warning("Not implemented yet: %s\n", name);
}

ALenum intern_alc_get_error(Device*) {
    auto& code = intern_alc_error_code;
    auto const previous = code;
    code = 0;
    return previous;
}

ALenum intern_al_get_error() {
    auto& code = intern_al_error_code;
    auto const previous = code;
    code = 0;
    return previous;
}

void* intern_al_get_proc_address() {
    return nullptr;
}

void intern_alc_get_integers(Device* device, ALenum parameter, ALsizei size, ALint* values) {
    if ((parameter == ALC_MINOR_VERSION || parameter == ALC_MAJOR_VERSION) && size >= 4) {
        *values = 1;
        return;
    }
    log_warning("Not implemented yet: internAlcGetIntegerv(%p, %d, %d)\n", static_cast<void*>(device), parameter, size);
}

void intern_al_distance_model(ALenum model) {
    if (model == AL_INVERSE_DISTANCE_CLAMPED) {
        return;
    }
    log_warning("internAlDistanceModel: Unsupported distance model %d\n", model);
}

void intern_al_listener_f(ALenum parameter, ALfloat value) {
    if (parameter != AL_GAIN) {
        report_unimplemented_function("internAlListenerf");
        return;
    }
    if (value == 1.0f) {
        return;
    }
    log_warning("internAlListenerf: unsupported gain\n");
}

char const* intern_alc_get_string(Device* device, ALenum parameter) {
    if (device == nullptr && parameter == ALC_DEFAULT_DEVICE_SPECIFIER) {
        return "intern";
    }
    if (device == nullptr && parameter == ALC_DEVICE_SPECIFIER) {
        return "intern\0";
    }
    if (device != nullptr && parameter == ALC_DEVICE_SPECIFIER) {
        auto* const internal = internal_openal_device.get();
        void* const implementation = internal != nullptr ? internal->implementation.get() : nullptr;
        if (implementation == static_cast<void*>(device)) {
            return "intern";
        }
        auto& code = intern_alc_error_code;
        if (code == 0) {
            code = AL_INVALID_OPERATION;
        }
        return "";
    }
    if (parameter == ALC_EXTENSIONS) {
        return "ALC_ENUMERATION_EXT ALC_SOFT_loopback";
    }
    log_warning("Not implemented yet: internAlcGetString (%p, 0x%x)\n", static_cast<void*>(device), parameter);
    return "";
}

char const* intern_al_get_string(ALenum parameter) {
    auto* const device = internal_openal_device.get();
    if (device != nullptr && device->opened) {
        auto const index = static_cast<std::uint32_t>(parameter - 0xb001);
        if (index < 4) {
            return intern_string_table()[index];
        }
    }
    log_warning("Not implemented yet: internAlGetString(0x%x)\n", parameter);
    return "";
}

void intern_alc_capture_samples() {
    report_unimplemented_function("internAlcCaptureSamples");
}

void intern_alc_capture_start() {
    report_unimplemented_function("internAlcCaptureStart");
}

void intern_alc_capture_stop() {
    report_unimplemented_function("internAlcCaptureStop");
}

void intern_alc_process_context() {
    report_unimplemented_function("internAlcProcessContext");
}

void intern_alc_suspend_context() {
    report_unimplemented_function("internAlcSuspendContext");
}

void intern_al_buffer3f() {
    report_unimplemented_function("internAlBuffer3f");
}

void intern_al_buffer3i() {
    report_unimplemented_function("internAlBuffer3i");
}

void intern_al_bufferf() {
    report_unimplemented_function("internAlBufferf");
}

void intern_al_bufferfv() {
    report_unimplemented_function("internAlBufferfv");
}

void intern_al_bufferi() {
    report_unimplemented_function("internAlBufferi");
}

void intern_al_bufferiv() {
    report_unimplemented_function("internAlBufferiv");
}

void intern_al_enable() {
    report_unimplemented_function("internAlEnable");
}

void intern_al_disable() {
    report_unimplemented_function("internAlDisable");
}

void intern_al_doppler_factorn() {
    report_unimplemented_function("internAlDopplerFactorn");
}

void intern_al_doppler_velocity() {
    report_unimplemented_function("internAlDopplerVelocity");
}

void intern_al_get_booleanv() {
    report_unimplemented_function("internAlGetBooleanv");
}

void intern_al_get_buffer3f() {
    report_unimplemented_function("internAlGetBuffer3f");
}

void intern_al_get_buffer3i() {
    report_unimplemented_function("internAlGetBuffer3i");
}

void intern_al_get_bufferf() {
    report_unimplemented_function("internAlGetBufferf");
}

void intern_al_get_bufferfv() {
    report_unimplemented_function("internAlGetBufferfv\n");
}

void intern_al_get_bufferiv() {
    report_unimplemented_function("internAlGetBufferiv");
}

void intern_al_get_doublev() {
    report_unimplemented_function("internAlGetDoublev");
}

void intern_al_get_floatv() {
    report_unimplemented_function("internAlGetFloatv");
}

void intern_al_get_integerv() {
    report_unimplemented_function("internAlGetIntegerv");
}

void intern_al_get_listener3f() {
    report_unimplemented_function("internAlGetListener3f");
}

void intern_al_get_listener3i() {
    report_unimplemented_function("internAlGetListener3i");
}

void intern_al_get_listenerf() {
    report_unimplemented_function("internAlGetListenerf");
}

void intern_al_get_listenerfv() {
    report_unimplemented_function("internAlGetListenerfv");
}

void intern_al_get_listeneri() {
    report_unimplemented_function("internAlGetListeneri");
}

void intern_al_get_listeneriv() {
    report_unimplemented_function("internAlGetListeneriv");
}

void intern_al_get_source3f() {
    report_unimplemented_function("internAlGetSource3f");
}

void intern_al_get_source3i() {
    report_unimplemented_function("internAlGetSource3i");
}

void intern_al_get_sourcefv() {
    report_unimplemented_function("internAlGetSourcefv");
}

void intern_al_get_sourceiv() {
    report_unimplemented_function("internAlGetSourceiv");
}

void intern_al_listener3f() {
    report_unimplemented_function("internAlListener3f");
}

void intern_al_listenerfv() {
    report_unimplemented_function("internAlListenerfv");
}

void intern_al_listeneri() {
    report_unimplemented_function("internAlListeneri");
}

void intern_al_listener3i() {
    report_unimplemented_function("internAlListener3i");
}

void intern_al_listeneriv() {
    report_unimplemented_function("internAlListeneriv");
}

void intern_al_source3i() {
    report_unimplemented_function("internAlSource3i");
}

void intern_al_sourceiv() {
    report_unimplemented_function("internAlSourceiv");
}

void intern_al_source_pausev() {
    report_unimplemented_function("internAlSourcePausev");
}

void intern_al_source_rewind() {
    report_unimplemented_function("internAlSourceRewind");
}

void intern_al_source_rewindv() {
    report_unimplemented_function("internAlSourceRewindv");
}

void intern_al_speed_of_sound() {
    report_unimplemented_function("internAlSpeedOfSound");
}

ALCboolean intern_alc_capture_close_device() {
    report_unimplemented_function("internAlcCaptureCloseDevice");
    return 0;
}

Device* intern_alc_capture_open_device() {
    report_unimplemented_function("internAlcCaptureOpenDevice");
    return nullptr;
}

Device* intern_alc_get_contexts_device() {
    report_unimplemented_function("internAlcGetContextsDevice");
    return nullptr;
}

Context* intern_alc_get_current_context() {
    report_unimplemented_function("internAlcGetCurrentContext");
    return nullptr;
}

ALenum intern_alc_get_enum_value() {
    report_unimplemented_function("internAlcGetEnumValue");
    return 0;
}

ALCboolean intern_al_get_boolean() {
    report_unimplemented_function("internAlGetBoolean");
    return 0;
}

double intern_al_get_double() {
    report_unimplemented_function("internAlGetDouble");
    return 0.0;
}

ALenum intern_al_get_enum_value() {
    report_unimplemented_function("internAlGetEnumValue");
    return 0;
}

float intern_al_get_float() {
    report_unimplemented_function("internAlGetFloat");
    return 0.0f;
}

ALint intern_al_get_integer() {
    report_unimplemented_function("internAlGetInteger");
    return 0;
}

ALCboolean intern_al_is_buffer() {
    report_unimplemented_function("internAlIsBuffer");
    return 0;
}

ALCboolean intern_al_is_enabled() {
    report_unimplemented_function("internAlIsEnabled");
    return 0;
}

ALCboolean intern_al_is_source() {
    report_unimplemented_function("internAlIsSource");
    return 0;
}

}
