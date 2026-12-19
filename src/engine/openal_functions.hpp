#pragma once

#include "engine/openal/openal.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
using openal::ALCboolean;

using openal::ALenum;

using openal::ALfloat;

using openal::ALint;

using openal::ALsizei;

using openal::ALuint;

using openal::Context;

using openal::Device;

struct DeviceRequest;
struct OpenAlCapabilities;

struct OpenAlFunctions {
    ALCboolean (*alc_capture_close_device)(Device*) = nullptr;
    Device* (*alc_capture_open_device)(char const*, ALuint, ALenum, ALsizei) = nullptr;
    void (*alc_capture_samples)(Device*, void*, ALsizei) = nullptr;
    void (*alc_capture_start)(Device*) = nullptr;
    void (*alc_capture_stop)(Device*) = nullptr;
    Device* (*alc_open_device)(char const*) = nullptr;
    ALCboolean (*alc_close_device)(Device*) = nullptr;
    void* (*alc_get_proc_address)(Device*, char const*) = nullptr;
    Context* (*alc_create_context)(Device*, ALint const*) = nullptr;
    ALCboolean (*alc_make_context_current)(Context*) = nullptr;
    void (*alc_destroy_context)(Context*) = nullptr;
    Context* (*alc_get_current_context)() = nullptr;
    Device* (*alc_get_contexts_device)(Context*) = nullptr;
    void (*alc_process_context)(Context*) = nullptr;
    void (*alc_suspend_context)(Context*) = nullptr;
    ALCboolean (*alc_is_extension_present)(Device*, char const*) = nullptr;
    ALenum (*alc_get_enum_value)(Device*, char const*) = nullptr;
    ALenum (*alc_get_error)(Device*) = nullptr;
    void (*alc_get_integers)(Device*, ALenum, ALsizei, ALint*) = nullptr;
    char const* (*alc_get_string)(Device*, ALenum) = nullptr;
    char const* (*alc_get_string_integer)(Device*, ALenum, ALsizei) = nullptr;
    ALCboolean (*alc_reset_device)(Device*, ALint const*) = nullptr;
    Device* (*alc_loopback_open_device)(char const*) = nullptr;
    ALCboolean (*alc_is_render_format_supported)(Device*, ALsizei, ALenum, ALenum) = nullptr;
    void (*alc_render_samples)(Device*, void*, ALsizei) = nullptr;
    ALCboolean (*al_get_boolean)(ALenum) = nullptr;
    void (*al_get_booleanv)(ALenum, ALCboolean*) = nullptr;
    ALint (*al_get_integer)(ALenum) = nullptr;
    void (*al_get_integerv)(ALenum, ALint*) = nullptr;
    double (*al_get_double)(ALenum) = nullptr;
    void (*al_get_doublev)(ALenum, double*) = nullptr;
    ALfloat (*al_get_float)(ALenum) = nullptr;
    void (*al_get_floatv)(ALenum, ALfloat*) = nullptr;
    char const* (*al_get_string)(ALenum) = nullptr;
    ALenum (*al_get_error)() = nullptr;
    ALCboolean (*al_is_extension_present)(char const*) = nullptr;
    void* (*al_get_proc_address)(char const*) = nullptr;
    ALenum (*al_get_enum_value)(char const*) = nullptr;
    void (*al_enable)(ALenum) = nullptr;
    void (*al_disable)(ALenum) = nullptr;
    ALCboolean (*al_is_enabled)(ALenum) = nullptr;
    void (*al_listener_f)(ALenum, ALfloat) = nullptr;
    void (*al_listener_3f)(ALenum, ALfloat, ALfloat, ALfloat) = nullptr;
    void (*al_listener_fv)(ALenum, ALfloat const*) = nullptr;
    void (*al_listener_i)(ALenum, ALint) = nullptr;
    void (*al_listener_3i)(ALenum, ALint, ALint, ALint) = nullptr;
    void (*al_listener_iv)(ALenum, ALint const*) = nullptr;
    void (*al_get_listener_f)(ALenum, ALfloat*) = nullptr;
    void (*al_get_listener_3f)(ALenum, ALfloat*, ALfloat*, ALfloat*) = nullptr;
    void (*al_get_listener_fv)(ALenum, ALfloat*) = nullptr;
    void (*al_get_listener_i)(ALenum, ALint*) = nullptr;
    void (*al_get_listener_3i)(ALenum, ALint*, ALint*, ALint*) = nullptr;
    void (*al_get_listener_iv)(ALenum, ALint*) = nullptr;
    void (*al_gen_buffers)(ALsizei, ALuint*) = nullptr;
    void (*al_delete_buffers)(ALsizei, ALuint const*) = nullptr;
    ALCboolean (*al_is_buffer)(ALuint) = nullptr;
    void (*al_buffer_data)(ALuint, ALenum, void const*, ALsizei, ALsizei) = nullptr;
    void (*al_buffer_f)(ALuint, ALenum, ALfloat) = nullptr;
    void (*al_buffer_3f)(ALuint, ALenum, ALfloat, ALfloat, ALfloat) = nullptr;
    void (*al_buffer_fv)(ALuint, ALenum, ALfloat const*) = nullptr;
    void (*al_buffer_i)(ALuint, ALenum, ALint) = nullptr;
    void (*al_buffer_3i)(ALuint, ALenum, ALint, ALint, ALint) = nullptr;
    void (*al_buffer_iv)(ALuint, ALenum, ALint const*) = nullptr;
    void (*al_get_buffer_f)(ALuint, ALenum, ALfloat*) = nullptr;
    void (*al_get_buffer_3f)(ALuint, ALenum, ALfloat*, ALfloat*, ALfloat*) = nullptr;
    void (*al_get_buffer_fv)(ALuint, ALenum, ALfloat*) = nullptr;
    void (*al_get_buffer_i)(ALuint, ALenum, ALint*) = nullptr;
    void (*al_get_buffer_3i)(ALuint, ALenum, ALint*, ALint*, ALint*) = nullptr;
    void (*al_get_buffer_iv)(ALuint, ALenum, ALint*) = nullptr;
    void (*al_gen_sources)(ALsizei, ALuint*) = nullptr;
    void (*al_delete_sources)(ALsizei, ALuint const*) = nullptr;
    ALCboolean (*al_is_source)(ALuint) = nullptr;
    void (*al_source_f)(ALuint, ALenum, ALfloat) = nullptr;
    void (*al_source_3f)(ALuint, ALenum, ALfloat, ALfloat, ALfloat) = nullptr;
    void (*al_source_fv)(ALuint, ALenum, ALfloat const*) = nullptr;
    void (*al_source_i)(ALuint, ALenum, ALint) = nullptr;
    void (*al_source_3i)(ALuint, ALenum, ALint, ALint, ALint) = nullptr;
    void (*al_source_iv)(ALuint, ALenum, ALint const*) = nullptr;
    void (*al_get_source_f)(ALuint, ALenum, ALfloat*) = nullptr;
    void (*al_get_source_3f)(ALuint, ALenum, ALfloat*, ALfloat*, ALfloat*) = nullptr;
    void (*al_get_source_fv)(ALuint, ALenum, ALfloat*) = nullptr;
    void (*al_get_source_i)(ALuint, ALenum, ALint*) = nullptr;
    void (*al_get_source_3i)(ALuint, ALenum, ALint*, ALint*, ALint*) = nullptr;
    void (*al_get_source_iv)(ALuint, ALenum, ALint*) = nullptr;
    void (*al_source_play)(ALuint) = nullptr;
    void (*al_source_playv)(ALsizei, ALuint const*) = nullptr;
    void (*al_source_stop)(ALuint) = nullptr;
    void (*al_source_stopv)(ALsizei, ALuint const*) = nullptr;
    void (*al_source_rewind)(ALuint) = nullptr;
    void (*al_source_rewindv)(ALsizei, ALuint const*) = nullptr;
    void (*al_source_pause)(ALuint) = nullptr;
    void (*al_source_pausev)(ALsizei, ALuint const*) = nullptr;
    void (*al_distance_model)(ALenum) = nullptr;
    void (*al_source_queue_buffers)(ALuint, ALsizei, ALuint const*) = nullptr;
    void (*al_source_unqueue_buffers)(ALuint, ALsizei, ALuint*) = nullptr;
    void (*al_doppler_factor)(ALfloat) = nullptr;
    void (*al_doppler_velocity)(ALfloat) = nullptr;
    void (*al_speed_of_sound)(ALfloat) = nullptr;
    void (*al_buffer_data_static)(ALuint, ALenum, void const*, ALsizei, ALsizei) = nullptr;
    void* asa_get_source = nullptr;
    ALenum (*asa_set_source)(ALuint, ALuint, void*, ALuint) = nullptr;
    void* asa_get_listener = nullptr;
    ALenum (*asa_set_listener)(ALuint, void*, ALuint) = nullptr;
    void (*al_gen_auxiliary_effect_slots)(ALsizei, ALuint*) = nullptr;
    void (*al_delete_auxiliary_effect_slots)(ALsizei, ALuint const*) = nullptr;
    void* al_is_auxiliary_effect_slot = nullptr;
    void (*al_auxiliary_effect_slot_i)(ALuint, ALenum, ALint) = nullptr;
    void* al_auxiliary_effect_slot_iv = nullptr;
    void* al_auxiliary_effect_slot_f = nullptr;
    void* al_auxiliary_effect_slot_fv = nullptr;
    void (*al_gen_effects)(ALsizei, ALuint*) = nullptr;
    void (*al_delete_effects)(ALsizei, ALuint const*) = nullptr;
    void* al_is_effect = nullptr;
    void (*al_effect_i)(ALuint, ALenum, ALint) = nullptr;
    void* al_effect_iv = nullptr;
    void (*al_effect_f)(ALuint, ALenum, ALfloat) = nullptr;
    void* al_effect_fv = nullptr;
    void (*al_gen_filters)(ALsizei, ALuint*) = nullptr;
    void (*al_delete_filters)(ALsizei, ALuint const*) = nullptr;
    void* al_is_filter = nullptr;
    void (*al_filter_i)(ALuint, ALenum, ALint) = nullptr;
    void* al_filter_iv = nullptr;
    void (*al_filter_f)(ALuint, ALenum, ALfloat) = nullptr;
    void* al_filter_fv = nullptr;

    static OpenAlFunctions& instance();
    bool check_al_error(char const* function_name) const;
    void delete_al_buffer(ALuint name, bool static_data) const;
    void set_asa_source(ALuint property, ALuint source, float value) const;
    void set_asa_listener(ALuint property, std::int32_t value) const;
    Device* open_requested_device(OpenAlCapabilities const& capabilities, DeviceRequest const& request, char const* chosen) const;
    bool close_failed_device(Device*& device, Context*& context) const;
    bool list_device_names(std::vector<std::string>& names, bool all_devices, bool& can_enumerate_all) const;
    template <typename Bind>
    void bind_functions(Bind bind);
    bool bound_completely(bool checked_when_reused);
};
}
