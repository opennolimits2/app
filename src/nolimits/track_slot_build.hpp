#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/vector.hpp"
#include "nolimits/option_names.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct Entity;
struct JobState;
struct XMLTagElement;
}

namespace nolimits {
struct CoasterStyleSettings;
struct PathTable;
struct TrackStyle;

struct Segment;
struct SectionSettings;

struct ModuleReplacement {
    std::string old_name;
    std::string new_name;
};

struct ModuleCamera {
    std::string name;
    engine::Matrix4x3rm<float> transform;
};

struct BoltPlacement {
    engine::Vector3<float> direction;
    engine::Vector3<float> position;
    float size = 0.02f;
    bool nut = false;
};

enum class BeamMaterial {
    tie,
    main,
};

struct ModuleBeam {
    engine::Vector3<float> from;
    engine::Vector3<float> to;
    engine::Vector3<float> start_bevel;
    engine::Vector3<float> end_bevel;
    float width = 0;
    float height = 0;
    BeamMaterial material = BeamMaterial::tie;
    bool has_start_bevel = false;
    bool has_end_bevel = false;
    bool rounded = false;
};

enum class BrakeShape {
    none,
    no_object,
    friction_brake,
    friction_brake_wooden,
    friction_brake_bandm,
    friction_brake_arrow,
    friction_brake_schwarzkopf,
    static_eddy_brake,
    static_eddy_brake_pseudo,
    moveable_eddy_brake,
};

enum class TransportShape {
    none,
    no_object,
    friction_tire,
    lsm,
    lsm_pseudo,
    lsm_small,
    lsm_large,
    lim,
    lim_pseudo,
    lim_small,
    lim_large,
};

enum class LongSegmentation {
    none,
    always,
    when_exclusive,
};

struct SegmentPlacementLayout {
    std::vector<double> first_brake_positions;
    std::vector<double> second_brake_positions;
    std::vector<double> first_transport_positions;
    std::vector<double> second_transport_positions;
    bool long_segmentation = false;
    bool placed_per_car = false;
};

struct TrackSegmentBuildContext;

struct SlotRequest {
    SectionSettings const* section_settings = nullptr;
    OptionNames const* options = nullptr;
    Segment const* segment = nullptr;
};
}
