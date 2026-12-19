#include "engine/environment_effects.hpp"

#include "engine/log_function.hpp"
#include "engine/openal_capabilities.hpp"
#include "engine/openal_functions.hpp"
#include "engine/openal/openal.hpp"
#include "engine/sound_layer_impl.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace engine {

namespace {

constexpr float SILENT_DECIBELS = -100.0f;
constexpr openal::ALuint ASA_REVERB_ON = 0x72766f6e;
constexpr openal::ALuint asa_reverb_room_type = 0x72767274;
constexpr std::int32_t asa_room_type_large_hall = 6;
constexpr std::int32_t ASA_QUALITY_MAXIMUM = 0x40;

}

char const* EnvironmentEffects::error_text(openal::ALenum error, std::array<char, 100>& buffer) {
    if (error == openal::AL_INVERSE_DISTANCE_CLAMPED) {
        return "AL_INVERSE_DISTANCE_CLAMPED";
    }
    std::snprintf(buffer.data(), buffer.size(), "%d", error);
    return buffer.data();
}

bool EnvironmentEffects::create_effect_objects() {
    auto const& functions = OpenAlFunctions::instance();
    std::array<char, 100> buffer;
    functions.al_get_error();
    auto const sends = OpenAlCapabilities::instance().efx_maximum_auxiliary_sends;
    if (sends <= 0) {
        log_detail("Not enough auxiliary sends available: %d\n", sends);
        return false;
    }
    functions.al_gen_auxiliary_effect_slots(1, &effect_slot);
    if (auto const error = functions.al_get_error(); error != openal::AL_NO_ERROR) {
        log_detail("Cannot create auxiliary effect slot: %s\n", error_text(error, buffer));
        return false;
    }
    functions.al_gen_filters(1, &filter);
    if (auto const error = functions.al_get_error(); error != openal::AL_NO_ERROR) {
        log_detail("Cannot create filter: %s\n", error_text(error, buffer));
        return false;
    }
    functions.al_filter_i(filter, openal::AL_FILTER_TYPE, openal::AL_FILTER_LOWPASS);
    if (auto const error = functions.al_get_error(); error != openal::AL_NO_ERROR) {
        log_detail("Cannot create low pass filter: %s\n", error_text(error, buffer));
        return false;
    }
    functions.al_gen_effects(1, &effect);
    if (auto const error = functions.al_get_error(); error != openal::AL_NO_ERROR) {
        log_detail("Cannot create effect: %s\n", error_text(error, buffer));
        return false;
    }
    functions.al_effect_i(effect, openal::AL_EFFECT_TYPE, openal::AL_EFFECT_REVERB);
    if (auto const error = functions.al_get_error(); error != openal::AL_NO_ERROR) {
        log_detail("Reverb effect not supported: %s\n", error_text(error, buffer));
        return false;
    }
    functions.al_auxiliary_effect_slot_i(effect_slot, openal::AL_EFFECTSLOT_EFFECT, static_cast<openal::ALint>(effect));
    if (auto const error = functions.al_get_error(); error != openal::AL_NO_ERROR) {
        log_detail("Cannot load effect into effect slot: %s\n", error_text(error, buffer));
        return false;
    }
    leveled_log()(LogLevel::detail, "%s", "...success\n");
    functions.al_auxiliary_effect_slot_i(effect_slot, openal::AL_EFFECTSLOT_AUXILIARY_SEND_AUTO, 0);
    functions.al_filter_f(filter, openal::AL_LOWPASS_GAIN, 1.0f);
    functions.al_filter_f(filter, openal::AL_LOWPASS_GAINHF, 1.0f);
    return true;
}

EnvironmentEffects::EnvironmentEffects(std::vector<openal::ALuint> const& source_names) : sources(source_names) {
    efx_available = OpenAlCapabilities::instance().efx;
    if (!efx_available) {
        return;
    }
    leveled_log()(LogLevel::detail, "%s", "Creating OpenAL EFX objects...\n");
    if (!create_effect_objects()) {
        leveled_log()(LogLevel::detail, "%s", "Error while creating EFX objects\n");
        release_effects();
    }
}

void EnvironmentEffects::release_effects() {
    if (!efx_available) {
        return;
    }
    auto const& functions = OpenAlFunctions::instance();
    for (auto const source : sources) {
        functions.al_source_i(source, openal::AL_DIRECT_FILTER, 0);
        functions.al_source_3i(source, openal::AL_AUXILIARY_SEND_FILTER, 0, 0, 0);
    }
    if (filter != 0) {
        functions.al_delete_filters(1, &filter);
        filter = 0;
    }
    if (effect_slot != 0) {
        functions.al_auxiliary_effect_slot_i(effect_slot, openal::AL_EFFECTSLOT_EFFECT, 0);
        functions.al_delete_auxiliary_effect_slots(1, &effect_slot);
        effect_slot = 0;
    }
    if (effect != 0) {
        functions.al_effect_i(effect, openal::AL_EFFECT_TYPE, openal::AL_EFFECT_NULL);
        functions.al_delete_effects(1, &effect);
        effect = 0;
    }
    efx_available = false;
}

EnvironmentEffects::~EnvironmentEffects() {
    release_effects();
}

float EnvironmentEffects::gain_to_decibels(float gain) {
    if (gain <= 0.00001f) {
        return SILENT_DECIBELS;
    }
    if (gain >= 1.0f) {
        return 0.0f;
    }
    auto const decibels = std::log10(gain) * 20.0f;
    return decibels > SILENT_DECIBELS ? std::fmin(decibels, 0.0f) : SILENT_DECIBELS;
}

void EnvironmentEffects::apply_to_source(openal::ALuint source, float direct, float first_send, float second_send) const {
    if (!efx_available) {
        if (!OpenAlCapabilities::instance().asa) {
            return;
        }
        OpenAlFunctions::instance().set_asa_source(0x7276736c, source, direct > 0 ? std::fmin(direct, 1.0f) : 0.0f);
        OpenAlFunctions::instance().set_asa_source(0x6f63636c, source, gain_to_decibels(1.0f - first_send));
        OpenAlFunctions::instance().set_asa_source(0x6f627374, source, gain_to_decibels(1.0f - second_send));
        return;
    }
    if (direct > 0) {
        OpenAlFunctions::instance().al_filter_f(filter, openal::AL_LOWPASS_GAIN, direct);
        auto const muffled = 1.0f - second_send;
        OpenAlFunctions::instance().al_filter_f(filter, openal::AL_LOWPASS_GAINHF, muffled * muffled);
        OpenAlFunctions::instance().al_source_3i(source, openal::AL_AUXILIARY_SEND_FILTER, static_cast<openal::ALint>(effect_slot), 0, static_cast<openal::ALint>(filter));
    } else {
        OpenAlFunctions::instance().al_source_3i(source, openal::AL_AUXILIARY_SEND_FILTER, 0, 0, 0);
    }
    if (!(first_send > 0)) {
        OpenAlFunctions::instance().al_source_i(source, openal::AL_DIRECT_FILTER, 0);
        return;
    }
    OpenAlFunctions::instance().al_filter_f(filter, openal::AL_LOWPASS_GAIN, 1.0f);
    auto const occluded = 1.0f - first_send;
    OpenAlFunctions::instance().al_filter_f(filter, openal::AL_LOWPASS_GAINHF, occluded * occluded);
    OpenAlFunctions::instance().al_source_i(source, openal::AL_DIRECT_FILTER, static_cast<openal::ALint>(filter));
}

void EnvironmentEffects::apply_preset(EnvironmentPreset preset) const {
    if (!efx_available) {
        if (!OpenAlCapabilities::instance().asa) {
            return;
        }
        if (preset != EnvironmentPreset::outdoor) {
            OpenAlFunctions::instance().set_asa_listener(ASA_REVERB_ON, 0);
            return;
        }
        OpenAlFunctions::instance().set_asa_listener(asa_reverb_room_type, asa_room_type_large_hall);
        OpenAlFunctions::instance().set_asa_listener(0x72767174, ASA_QUALITY_MAXIMUM);
        OpenAlFunctions::instance().set_asa_listener(ASA_REVERB_ON, 1);
        return;
    }
    if (preset == EnvironmentPreset::none) {
        OpenAlFunctions::instance().al_auxiliary_effect_slot_i(effect_slot, openal::AL_EFFECTSLOT_EFFECT, 0);
        return;
    }
    if (preset != EnvironmentPreset::outdoor) {
        log_at_level(LogLevel::warning)("EFX type not implemented yet: %d\n", static_cast<std::uint32_t>(preset));
        OpenAlFunctions::instance().al_auxiliary_effect_slot_i(effect_slot, openal::AL_EFFECTSLOT_EFFECT, 0);
        return;
    }
    auto const reflections_gain = 0.3162f;
    OpenAlFunctions::instance().al_effect_f(effect, 1, 0.3071f);
    OpenAlFunctions::instance().al_effect_f(effect, 2, 0.8f);
    OpenAlFunctions::instance().al_effect_f(effect, 3, reflections_gain);
    OpenAlFunctions::instance().al_effect_f(effect, 4, reflections_gain);
    OpenAlFunctions::instance().al_effect_f(effect, 5, 2.81f);
    OpenAlFunctions::instance().al_effect_f(effect, 6, 0.14f);
    OpenAlFunctions::instance().al_effect_f(effect, 7, 1.6387f);
    OpenAlFunctions::instance().al_effect_f(effect, 8, 0.014f);
    OpenAlFunctions::instance().al_effect_f(effect, 9, 3.2471f);
    OpenAlFunctions::instance().al_effect_f(effect, 10, 0.021f);
    OpenAlFunctions::instance().al_effect_f(effect, 11, 0.9943f);
    OpenAlFunctions::instance().al_effect_f(effect, 12, 0.0f);
    OpenAlFunctions::instance().al_effect_i(effect, 13, 1);
    OpenAlFunctions::instance().al_auxiliary_effect_slot_i(effect_slot, openal::AL_EFFECTSLOT_EFFECT, static_cast<openal::ALint>(effect));
}

}
