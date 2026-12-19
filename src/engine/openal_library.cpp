#include "engine/internal_openal_device.hpp"

#include "engine/log_function.hpp"
#include "engine/openal_capabilities.hpp"
#include "engine/openal_functions.hpp"
#include "engine/openal/internal_functions.hpp"
#include "engine/openal_library.hpp"

#include <cstdint>
#include <memory>

namespace engine {
extern "C" {
ALCboolean alcCaptureCloseDevice(Device*);
Device* alcCaptureOpenDevice(char const*, ALuint, ALenum, ALsizei);
void alcCaptureSamples(Device*, void*, ALsizei);
void alcCaptureStart(Device*);
void alcCaptureStop(Device*);
Device* alcOpenDevice(char const*);
ALCboolean alcCloseDevice(Device*);
void* alcGetProcAddress(Device*, char const*);
Context* alcCreateContext(Device*, ALint const*);
ALCboolean alcMakeContextCurrent(Context*);
void alcDestroyContext(Context*);
Context* alcGetCurrentContext();
Device* alcGetContextsDevice(Context*);
void alcProcessContext(Context*);
void alcSuspendContext(Context*);
ALCboolean alcIsExtensionPresent(Device*, char const*);
ALenum alcGetEnumValue(Device*, char const*);
ALenum alcGetError(Device*);
void alcGetIntegerv(Device*, ALenum, ALsizei, ALint*);
char const* alcGetString(Device*, ALenum);
ALCboolean alGetBoolean(ALenum);
void alGetBooleanv(ALenum, ALCboolean*);
ALint alGetInteger(ALenum);
void alGetIntegerv(ALenum, ALint*);
double alGetDouble(ALenum);
void alGetDoublev(ALenum, double*);
ALfloat alGetFloat(ALenum);
void alGetFloatv(ALenum, ALfloat*);
char const* alGetString(ALenum);
ALenum alGetError();
ALCboolean alIsExtensionPresent(char const*);
void* alGetProcAddress(char const*);
ALenum alGetEnumValue(char const*);
void alEnable(ALenum);
void alDisable(ALenum);
ALCboolean alIsEnabled(ALenum);
void alListenerf(ALenum, ALfloat);
void alListener3f(ALenum, ALfloat, ALfloat, ALfloat);
void alListenerfv(ALenum, ALfloat const*);
void alListeneri(ALenum, ALint);
void alListener3i(ALenum, ALint, ALint, ALint);
void alListeneriv(ALenum, ALint const*);
void alGetListenerf(ALenum, ALfloat*);
void alGetListener3f(ALenum, ALfloat*, ALfloat*, ALfloat*);
void alGetListenerfv(ALenum, ALfloat*);
void alGetListeneri(ALenum, ALint*);
void alGetListener3i(ALenum, ALint*, ALint*, ALint*);
void alGetListeneriv(ALenum, ALint*);
void alGenBuffers(ALsizei, ALuint*);
void alDeleteBuffers(ALsizei, ALuint const*);
ALCboolean alIsBuffer(ALuint);
void alBufferData(ALuint, ALenum, void const*, ALsizei, ALsizei);
void alBufferf(ALuint, ALenum, ALfloat);
void alBuffer3f(ALuint, ALenum, ALfloat, ALfloat, ALfloat);
void alBufferfv(ALuint, ALenum, ALfloat const*);
void alBufferi(ALuint, ALenum, ALint);
void alBuffer3i(ALuint, ALenum, ALint, ALint, ALint);
void alBufferiv(ALuint, ALenum, ALint const*);
void alGetBufferf(ALuint, ALenum, ALfloat*);
void alGetBuffer3f(ALuint, ALenum, ALfloat*, ALfloat*, ALfloat*);
void alGetBufferfv(ALuint, ALenum, ALfloat*);
void alGetBufferi(ALuint, ALenum, ALint*);
void alGetBuffer3i(ALuint, ALenum, ALint*, ALint*, ALint*);
void alGetBufferiv(ALuint, ALenum, ALint*);
void alGenSources(ALsizei, ALuint*);
void alDeleteSources(ALsizei, ALuint const*);
ALCboolean alIsSource(ALuint);
void alSourcef(ALuint, ALenum, ALfloat);
void alSource3f(ALuint, ALenum, ALfloat, ALfloat, ALfloat);
void alSourcefv(ALuint, ALenum, ALfloat const*);
void alSourcei(ALuint, ALenum, ALint);
void alSource3i(ALuint, ALenum, ALint, ALint, ALint);
void alSourceiv(ALuint, ALenum, ALint const*);
void alGetSourcef(ALuint, ALenum, ALfloat*);
void alGetSource3f(ALuint, ALenum, ALfloat*, ALfloat*, ALfloat*);
void alGetSourcefv(ALuint, ALenum, ALfloat*);
void alGetSourcei(ALuint, ALenum, ALint*);
void alGetSource3i(ALuint, ALenum, ALint*, ALint*, ALint*);
void alGetSourceiv(ALuint, ALenum, ALint*);
void alSourcePlay(ALuint);
void alSourcePlayv(ALsizei, ALuint const*);
void alSourceStop(ALuint);
void alSourceStopv(ALsizei, ALuint const*);
void alSourceRewind(ALuint);
void alSourceRewindv(ALsizei, ALuint const*);
void alSourcePause(ALuint);
void alSourcePausev(ALsizei, ALuint const*);
void alDistanceModel(ALenum);
void alSourceQueueBuffers(ALuint, ALsizei, ALuint const*);
void alSourceUnqueueBuffers(ALuint, ALsizei, ALuint*);
void alDopplerFactor(ALfloat);
void alDopplerVelocity(ALfloat);
void alSpeedOfSound(ALfloat);
}

namespace {
std::uint8_t system_openal_loaded = 0;
std::uint8_t internal_openal_loaded = 0;
}

template <typename Bind>
void OpenAlFunctions::bind_functions(Bind bind) {
    using namespace openal;
    bind(alc_capture_close_device, &alcCaptureCloseDevice, &intern_alc_capture_close_device, true);
    bind(alc_capture_open_device, &alcCaptureOpenDevice, &intern_alc_capture_open_device, true);
    bind(alc_capture_samples, &alcCaptureSamples, &intern_alc_capture_samples, true);
    bind(alc_capture_start, &alcCaptureStart, &intern_alc_capture_start, true);
    bind(alc_capture_stop, &alcCaptureStop, &intern_alc_capture_stop, true);
    bind(alc_open_device, &alcOpenDevice, &intern_alc_open_device, true);
    bind(alc_close_device, &alcCloseDevice, &intern_alc_close_device, true);
    bind(alc_get_proc_address, &alcGetProcAddress, &intern_alc_get_proc_address, true);
    bind(alc_create_context, &alcCreateContext, &intern_alc_create_context, true);
    bind(alc_make_context_current, &alcMakeContextCurrent, &intern_alc_make_context_current, true);
    bind(alc_destroy_context, &alcDestroyContext, &intern_alc_destroy_context, true);
    bind(alc_get_current_context, &alcGetCurrentContext, &intern_alc_get_current_context, true);
    bind(alc_get_contexts_device, &alcGetContextsDevice, &intern_alc_get_contexts_device, true);
    bind(alc_process_context, &alcProcessContext, &intern_alc_process_context, true);
    bind(alc_suspend_context, &alcSuspendContext, &intern_alc_suspend_context, true);
    bind(alc_is_extension_present, &alcIsExtensionPresent, &intern_alc_is_extension_present, true);
    bind(alc_get_enum_value, &alcGetEnumValue, &intern_alc_get_enum_value, true);
    bind(alc_get_error, &alcGetError, &intern_alc_get_error, true);
    bind(alc_get_integers, &alcGetIntegerv, &intern_alc_get_integers, true);
    bind(alc_get_string, &alcGetString, &intern_alc_get_string, true);
    bind(al_get_boolean, &alGetBoolean, &intern_al_get_boolean, true);
    bind(al_get_booleanv, &alGetBooleanv, &intern_al_get_booleanv, true);
    bind(al_get_integer, &alGetInteger, &intern_al_get_integer, true);
    bind(al_get_integerv, &alGetIntegerv, &intern_al_get_integerv, true);
    bind(al_get_double, &alGetDouble, &intern_al_get_double, true);
    bind(al_get_doublev, &alGetDoublev, &intern_al_get_doublev, true);
    bind(al_get_float, &alGetFloat, &intern_al_get_float, true);
    bind(al_get_floatv, &alGetFloatv, &intern_al_get_floatv, true);
    bind(al_get_string, &alGetString, &intern_al_get_string, true);
    bind(al_get_error, &alGetError, &intern_al_get_error, true);
    bind(al_is_extension_present, &alIsExtensionPresent, &intern_al_is_extension_present, true);
    bind(al_get_proc_address, &alGetProcAddress, &intern_al_get_proc_address, true);
    bind(al_get_enum_value, &alGetEnumValue, &intern_al_get_enum_value, true);
    bind(al_enable, &alEnable, &intern_al_enable, true);
    bind(al_disable, &alDisable, &intern_al_disable, false);
    bind(al_is_enabled, &alIsEnabled, &intern_al_is_enabled, false);
    bind(al_listener_f, &alListenerf, &intern_al_listener_f, false);
    bind(al_listener_3f, &alListener3f, &intern_al_listener3f, false);
    bind(al_listener_fv, &alListenerfv, &intern_al_listenerfv, false);
    bind(al_listener_i, &alListeneri, &intern_al_listeneri, false);
    bind(al_listener_3i, &alListener3i, &intern_al_listener3i, false);
    bind(al_listener_iv, &alListeneriv, &intern_al_listeneriv, false);
    bind(al_get_listener_f, &alGetListenerf, &intern_al_get_listenerf, false);
    bind(al_get_listener_3f, &alGetListener3f, &intern_al_get_listener3f, false);
    bind(al_get_listener_fv, &alGetListenerfv, &intern_al_get_listenerfv, false);
    bind(al_get_listener_i, &alGetListeneri, &intern_al_get_listeneri, false);
    bind(al_get_listener_3i, &alGetListener3i, &intern_al_get_listener3i, false);
    bind(al_get_listener_iv, &alGetListeneriv, &intern_al_get_listeneriv, false);
    bind(al_gen_buffers, &alGenBuffers, &intern_al_gen_buffers, false);
    bind(al_delete_buffers, &alDeleteBuffers, &intern_al_delete_buffers, false);
    bind(al_is_buffer, &alIsBuffer, &intern_al_is_buffer, false);
    bind(al_buffer_data, &alBufferData, &intern_al_buffer_data, false);
    bind(al_buffer_f, &alBufferf, &intern_al_bufferf, false);
    bind(al_buffer_3f, &alBuffer3f, &intern_al_buffer3f, false);
    bind(al_buffer_fv, &alBufferfv, &intern_al_bufferfv, false);
    bind(al_buffer_i, &alBufferi, &intern_al_bufferi, false);
    bind(al_buffer_3i, &alBuffer3i, &intern_al_buffer3i, false);
    bind(al_buffer_iv, &alBufferiv, &intern_al_bufferiv, false);
    bind(al_get_buffer_f, &alGetBufferf, &intern_al_get_bufferf, false);
    bind(al_get_buffer_3f, &alGetBuffer3f, &intern_al_get_buffer3f, false);
    bind(al_get_buffer_fv, &alGetBufferfv, &intern_al_get_bufferfv, false);
    bind(al_get_buffer_i, &alGetBufferi, &intern_al_get_bufferi, false);
    bind(al_get_buffer_3i, &alGetBuffer3i, &intern_al_get_buffer3i, false);
    bind(al_get_buffer_iv, &alGetBufferiv, &intern_al_get_bufferiv, false);
    bind(al_gen_sources, &alGenSources, &intern_al_gen_sources, false);
    bind(al_delete_sources, &alDeleteSources, &intern_al_delete_sources, false);
    bind(al_is_source, &alIsSource, &intern_al_is_source, false);
    bind(al_source_f, &alSourcef, &intern_al_sourcef, false);
    bind(al_source_3f, &alSource3f, &intern_al_source3f, false);
    bind(al_source_fv, &alSourcefv, &intern_al_sourcefv, false);
    bind(al_source_i, &alSourcei, &intern_al_sourcei, false);
    bind(al_source_3i, &alSource3i, &intern_al_source3i, false);
    bind(al_source_iv, &alSourceiv, &intern_al_sourceiv, false);
    bind(al_get_source_f, &alGetSourcef, &intern_al_get_sourcef, false);
    bind(al_get_source_3f, &alGetSource3f, &intern_al_get_source3f, false);
    bind(al_get_source_fv, &alGetSourcefv, &intern_al_get_sourcefv, false);
    bind(al_get_source_i, &alGetSourcei, &intern_al_get_sourcei, false);
    bind(al_get_source_3i, &alGetSource3i, &intern_al_get_source3i, false);
    bind(al_get_source_iv, &alGetSourceiv, &intern_al_get_sourceiv, false);
    bind(al_source_play, &alSourcePlay, &intern_al_source_play, false);
    bind(al_source_playv, &alSourcePlayv, &intern_al_source_playv, false);
    bind(al_source_stop, &alSourceStop, &intern_al_source_stop, false);
    bind(al_source_stopv, &alSourceStopv, &intern_al_source_stopv, false);
    bind(al_source_rewind, &alSourceRewind, &intern_al_source_rewind, false);
    bind(al_source_rewindv, &alSourceRewindv, &intern_al_source_rewindv, false);
    bind(al_source_pause, &alSourcePause, &intern_al_source_pause, false);
    bind(al_source_pausev, &alSourcePausev, &intern_al_source_pausev, false);
    bind(al_distance_model, &alDistanceModel, &intern_al_distance_model, false);
    bind(al_source_queue_buffers, &alSourceQueueBuffers, &intern_al_source_queue_buffers, false);
    bind(al_source_unqueue_buffers, &alSourceUnqueueBuffers, &intern_al_source_unqueue_buffers, false);
    bind(al_doppler_factor, &alDopplerFactor, &intern_al_doppler_factorn, false);
    bind(al_doppler_velocity, &alDopplerVelocity, &intern_al_doppler_velocity, false);
    bind(al_speed_of_sound, &alSpeedOfSound, &intern_al_speed_of_sound, false);
}

bool OpenAlFunctions::bound_completely(bool checked_when_reused) {
    auto complete = true;
    bind_functions([&](auto& slot, auto, auto, bool checked) {
        if (checked == checked_when_reused && slot == nullptr) {
            complete = false;
        }
    });
    return complete;
}

FilePath& openal_library_path() {
    static FilePath path;
    return path;
}

bool openal_library_loaded() {
    if (internal_openal_loaded != 0) {
        return internal_openal_device != nullptr;
    }
    return (system_openal_loaded & 1) != 0;
}

bool load_openal_library(FilePath const& library, std::uint64_t, std::uint32_t use_internal) {
    if (openal_library_loaded()) {
        return true;
    }
    auto& functions = OpenAlFunctions::instance();
    auto complete = true;
    if (use_internal == 0) {
        functions.bind_functions([](auto& slot, auto system, auto, bool) { slot = system; });
        system_openal_loaded = 1;
    } else if (internal_openal_device == nullptr) {
        internal_openal_device = std::make_unique<InternalOpenAlDevice>();
        functions.bind_functions([](auto& slot, auto, auto internal, bool) {
            slot = reinterpret_cast<std::remove_reference_t<decltype(slot)>>(reinterpret_cast<void (*)()>(internal));
        });
        internal_openal_loaded = 1;
    } else {
        complete = functions.bound_completely(true);
    }
    if (complete && functions.bound_completely(false)) {
        openal_library_path().assign(library);
        return openal_library_loaded();
    }
    leveled_log()(LogLevel::detail, "%s", "OpenAL Library not complete\n");
    release_openal_library();
    return openal_library_loaded();
}

void release_openal_library() {
    if (internal_openal_loaded == 1) {
        internal_openal_device.reset();
        internal_openal_loaded = 0;
    } else {
        system_openal_loaded = 0;
    }
    auto& functions = OpenAlFunctions::instance();
    auto const loopback_open_device = functions.alc_loopback_open_device;
    auto const is_render_format_supported = functions.alc_is_render_format_supported;
    auto const render_samples = functions.alc_render_samples;
    functions = {};
    functions.alc_loopback_open_device = loopback_open_device;
    functions.alc_is_render_format_supported = is_render_format_supported;
    functions.alc_render_samples = render_samples;
    auto& capabilities = OpenAlCapabilities::instance();
    capabilities.static_buffer = false;
    capabilities.efx = false;
    capabilities.asa = false;
    capabilities.hrtf = false;
    capabilities.efx_major_version = 0;
    capabilities.efx_minor_version = 0;
    capabilities.efx_maximum_auxiliary_sends = 0;
    openal_library_path().clear();
}
}
