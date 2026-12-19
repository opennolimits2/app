#pragma once

#include "engine/gui/gui_window.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_message_index.hpp"
#include "nolimits/pick_object_iterator.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
struct NL4DParameterPoint;
struct NLCoaster;
struct CustomTrack;
struct PickObject;
struct RollPoint;
struct NLSection;
struct Segment;
struct Support;
struct NLSpecialTrack;
struct TrackPoint;
struct UnitSystem;
struct SectionSettings;
struct TrackTriggerPoint;
struct NLVertex;

struct EditorSelectedPick {
    Support* object = nullptr;
    bool several = false;
};

double vertex_weight_slider_value(double weight);
double limit_vertex_weight(double weight);
double vertex_weight_from_slider_value(double value);
}
