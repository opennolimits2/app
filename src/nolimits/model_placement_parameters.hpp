#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace nolimits {
struct ModelPlacementParameters {
    float scale = 1.0f;
    float vertical_offset = 0;
    float bolt_size = 0;
    bool places_bolts;
    bool first_model_option;
    bool second_model_option;
    bool first_bolt_option;
    bool rotated_half_turn;
    bool second_bolt_option;
    std::map<std::string, engine::IntrusivePointer<engine::RefObject>> replacement_materials;

    ModelPlacementParameters() : places_bolts(false), first_model_option(false), second_model_option(false), first_bolt_option(false), rotated_half_turn(false), second_bolt_option(false) {}
};

void set_replacement_material(ModelPlacementParameters& parameters, char const* key, engine::RefObject* const& material);
}
