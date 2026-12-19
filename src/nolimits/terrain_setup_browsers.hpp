#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

namespace nolimits {

struct MultiBrowserDialog;

MultiBrowserDialog* open_footstep_sound_browser();
MultiBrowserDialog* open_water_setup_browser();
MultiBrowserDialog* open_layers_setup_browser();
MultiBrowserDialog* open_layer_browser();

engine::IntrusivePointer<engine::RefObject> create_layer_setup_preview_loader();

}
