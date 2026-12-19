#pragma once

#include <cstdint>

namespace engine::openal {

using ALuint = std::uint32_t;
using ALint = std::int32_t;
using ALsizei = std::int32_t;
using ALenum = std::int32_t;
using ALfloat = float;
using ALCboolean = std::uint8_t;

struct Device;
struct Context;

constexpr ALenum AL_NO_ERROR = 0;
constexpr ALenum AL_INVALID_NAME = 0xa001;
constexpr ALenum AL_INVALID_ENUM = 0xa002;
constexpr ALenum AL_INVALID_VALUE = 0xa003;
constexpr ALenum AL_INVALID_OPERATION = 0xa004;
constexpr ALenum AL_OUT_OF_MEMORY = 0xa005;
constexpr ALenum AL_PITCH = 0x1003;
constexpr ALenum AL_POSITION = 0x1004;
constexpr ALenum AL_VELOCITY = 0x1006;
constexpr ALenum AL_LOOPING = 0x1007;
constexpr ALenum AL_BUFFER = 0x1009;
constexpr ALenum AL_GAIN = 0x100a;
constexpr ALenum AL_SOURCE_STATE = 0x1010;
constexpr ALenum AL_INITIAL = 0x1011;
constexpr ALenum AL_PLAYING = 0x1012;
constexpr ALenum AL_BUFFERS_QUEUED = 0x1015;
constexpr ALenum AL_BUFFERS_PROCESSED = 0x1016;
constexpr ALenum AL_REFERENCE_DISTANCE = 0x1020;
constexpr ALenum AL_ROLLOFF_FACTOR = 0x1021;
constexpr ALenum AL_MAX_DISTANCE = 0x1023;
constexpr ALenum AL_SAMPLE_OFFSET = 0x1025;
constexpr ALenum AL_FORMAT_MONO8 = 0x1100;
constexpr ALenum AL_FORMAT_MONO16 = 0x1101;
constexpr ALenum AL_FORMAT_STEREO8 = 0x1102;
constexpr ALenum AL_FORMAT_STEREO16 = 0x1103;
constexpr ALenum AL_DIRECT_FILTER = 0x20005;
constexpr ALenum AL_AUXILIARY_SEND_FILTER = 0x20006;
constexpr ALenum AL_LOWPASS_GAIN = 0x1;
constexpr ALenum AL_LOWPASS_GAINHF = 0x2;
constexpr ALenum AL_EFFECTSLOT_EFFECT = 0x1;
constexpr ALenum ALC_HRTF_STATUS_SOFT = 0x1993;
constexpr ALenum ALC_HRTF_SOFT = 0x1992;
constexpr ALint ALC_HRTF_DISABLED_SOFT = 0;
constexpr ALint ALC_HRTF_ENABLED_SOFT = 1;
constexpr ALint ALC_HRTF_REQUIRED_SOFT = 3;
constexpr ALint ALC_HRTF_HEADPHONES_DETECTED_SOFT = 4;
constexpr ALint ALC_HRTF_UNSUPPORTED_FORMAT_SOFT = 5;
constexpr ALenum AL_INVERSE_DISTANCE_CLAMPED = 0xd002;
constexpr ALenum ALC_MAJOR_VERSION = 0x1000;
constexpr ALenum ALC_MINOR_VERSION = 0x1001;
constexpr ALenum ALC_DEFAULT_DEVICE_SPECIFIER = 0x1004;
constexpr ALenum ALC_DEVICE_SPECIFIER = 0x1005;
constexpr ALenum ALC_EXTENSIONS = 0x1006;
constexpr ALenum ALC_FREQUENCY = 0x1007;
constexpr ALenum ALC_ALL_DEVICES_SPECIFIER = 0x1013;
constexpr ALenum ALC_FORMAT_CHANNELS_SOFT = 0x1990;
constexpr ALenum ALC_FORMAT_TYPE_SOFT = 0x1991;
constexpr ALenum ALC_STEREO_SOFT = 0x1501;
constexpr ALenum ALC_SHORT_SOFT = 0x1402;
constexpr ALenum ALC_FLOAT_SOFT = 0x1406;
constexpr ALenum AL_VENDOR = 0xb001;
constexpr ALenum AL_VERSION = 0xb002;
constexpr ALenum AL_RENDERER = 0xb003;
constexpr ALenum AL_EXTENSIONS = 0xb004;
constexpr ALenum ALC_EFX_MAJOR_VERSION = 0x20001;
constexpr ALenum ALC_EFX_MINOR_VERSION = 0x20002;
constexpr ALenum ALC_MAX_AUXILIARY_SENDS = 0x20003;
constexpr ALenum AL_EFFECT_TYPE = 0x8001;
constexpr ALenum AL_FILTER_TYPE = 0x8001;
constexpr ALenum AL_EFFECTSLOT_AUXILIARY_SEND_AUTO = 0x3;
constexpr ALint AL_EFFECT_NULL = 0;
constexpr ALint AL_EFFECT_REVERB = 0x1;
constexpr ALint AL_FILTER_LOWPASS = 0x1;

inline char const* al_error_text(openal::ALenum error) {
    switch (error) {
    case openal::AL_INVALID_NAME:
        return "invalid name";
    case openal::AL_INVALID_VALUE:
        return "invalid value";
    case openal::AL_INVALID_OPERATION:
        return "invalid operation";
    case openal::AL_OUT_OF_MEMORY:
        return "out of memory";
    default:
        return "unknown error";
    }
}
}
