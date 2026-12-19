#include "nolimits/coaster_and_track_style_consts.hpp"

#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
struct DoubleProperty {
    char const* name;
    bool ConstsType::* seen;
    double ConstsType::* value;
    char const* brake_only_message;
};

template <typename Shape>
struct ShapeName {
    char const* name;
    Shape shape;
};

constexpr std::array DOUBLE_PROPERTIES = {
    DoubleProperty{"gap", &ConstsType::gap_seen, &ConstsType::gap, nullptr},
    DoubleProperty{"startendgap", &ConstsType::start_end_gap_seen, &ConstsType::start_end_gap, nullptr},
    DoubleProperty{"gapwhentransporta", &ConstsType::gap_when_transport_a_seen, &ConstsType::gap_when_transport_a,
                   "gapwhentransporta only allowed in brake"},
    DoubleProperty{"gapwhentransportb", &ConstsType::gap_when_transport_b_seen, &ConstsType::gap_when_transport_b,
                   "gapwhentransportb only allowed in brake"},
    DoubleProperty{"tieintersectgap", &ConstsType::tie_intersect_gap_seen, &ConstsType::tie_intersect_gap, nullptr},
    DoubleProperty{"tieintersectoffset", &ConstsType::tie_intersect_offset_seen, &ConstsType::tie_intersect_offset, nullptr},
    DoubleProperty{"rascintersectgap", &ConstsType::rasc_intersect_gap_seen, &ConstsType::rasc_intersect_gap, nullptr},
    DoubleProperty{"rascintersectoffset", &ConstsType::rasc_intersect_offset_seen, &ConstsType::rasc_intersect_offset, nullptr},
    DoubleProperty{"catwalksupintersectgap", &ConstsType::catwalks_up_intersect_gap_seen, &ConstsType::catwalks_up_intersect_gap,
                   nullptr},
};

constexpr std::array BRAKE_SHAPES = {
    ShapeName{"friction_brake", BrakeShape::friction_brake},
    ShapeName{"friction_brake_arrow", BrakeShape::friction_brake_arrow},
    ShapeName{"friction_brake_bandm", BrakeShape::friction_brake_bandm},
    ShapeName{"friction_brake_schwarzkopf", BrakeShape::friction_brake_schwarzkopf},
    ShapeName{"friction_brake_wooden", BrakeShape::friction_brake_wooden},
    ShapeName{"moveable_eddy_brake", BrakeShape::moveable_eddy_brake},
    ShapeName{"static_eddy_brake", BrakeShape::static_eddy_brake},
    ShapeName{"static_eddy_brake_pseudo", BrakeShape::static_eddy_brake_pseudo},
    ShapeName{"no_object", BrakeShape::no_object},
};

constexpr std::array TRANSPORT_SHAPES = {
    ShapeName{"friction_tire", TransportShape::friction_tire}, ShapeName{"lim", TransportShape::lim},
    ShapeName{"lim_large", TransportShape::lim_large},         ShapeName{"lim_pseudo", TransportShape::lim_pseudo},
    ShapeName{"lim_small", TransportShape::lim_small},         ShapeName{"lsm", TransportShape::lsm},
    ShapeName{"lsm_large", TransportShape::lsm_large},         ShapeName{"lsm_pseudo", TransportShape::lsm_pseudo},
    ShapeName{"lsm_small", TransportShape::lsm_small},         ShapeName{"no_object", TransportShape::no_object},
};

bool parse_double_property(engine::JobState& job, engine::XMLTagElement const& element, ConstsType& type, DoubleProperty const& property) {
    if (type.*property.seen) {
        job.add_error_formatted("multiple %s", element.name.c_str());
        return false;
    }
    if (!element.get_double_text(type.*property.value)) {
        job.add_error_formatted("invalid double %s", element.name.c_str());
        return false;
    }
    type.*property.seen = true;
    if (property.brake_only_message != nullptr && type.category != ConstsTypeCategory::brake) {
        job.add_error(property.brake_only_message);
        return false;
    }
    return true;
}

template <typename Shape, std::size_t count>
bool parse_shape_name(std::array<ShapeName<Shape>, count> const& shapes, std::string const& text, Shape& shape) {
    for (auto const& candidate : shapes) {
        if (text == candidate.name) {
            shape = candidate.shape;
            return true;
        }
    }
    return false;
}

bool parse_modules_property(engine::JobState& job, engine::XMLTagElement const& element, ConstsType& type) {
    if (type.modules_seen) {
        job.add_error_formatted("multiple %s", element.name.c_str());
        return false;
    }
    if (!element.get_text(type.modules)) {
        job.add_error_formatted("invalid %s", element.name.c_str());
        return false;
    }
    type.modules_seen = true;
    return true;
}
}

bool ConstsType::parse_bool_property(engine::JobState& job, engine::XMLTagElement const& element, bool& seen, bool& value) {
    if (seen) {
        job.add_error_formatted("multiple %s", element.name.c_str());
        return false;
    }
    auto const* const text = element.text();
    if (text == nullptr) {
        job.add_error_formatted("invalid %s", element.name.c_str());
        return false;
    }
    if (*text == "true") {
        value = true;
        seen = true;
        return true;
    }
    if (*text == "false") {
        value = false;
        seen = true;
        return true;
    }
    job.add_error_formatted("invalid bool %s", element.name.c_str());
    return false;
}

bool ConstsType::parse_long_segmentation(engine::JobState& job, engine::XMLTagElement const& element) {
    if (long_segmentation_seen) {
        job.add_error_formatted("multiple %s", element.name.c_str());
        return false;
    }
    std::string text;
    if (!element.get_text(text)) {
        job.add_error_formatted("invalid %s", element.name.c_str());
        return false;
    }
    long_segmentation_seen = true;
    if (text == "always") {
        long_segmentation = LongSegmentation::always;
        return true;
    }
    if (text == "when_exclusive") {
        long_segmentation = LongSegmentation::when_exclusive;
        return true;
    }
    if (text == "none") {
        long_segmentation = LongSegmentation::none;
        return true;
    }
    job.add_error_formatted("unknown segmentation: %s", text.c_str());
    return false;
}

bool ConstsType::parse_shape_property(engine::JobState& job, engine::XMLTagElement const& element) {
    if (shape_seen) {
        job.add_error_formatted("multiple %s", element.name.c_str());
        return false;
    }
    std::string text;
    if (!element.get_text(text)) {
        job.add_error_formatted("invalid %s", element.name.c_str());
        return false;
    }
    shape_seen = true;
    if (category == ConstsTypeCategory::brake) {
        if (parse_shape_name(BRAKE_SHAPES, text, brake_shape)) {
            return true;
        }
        job.add_error_formatted("unknown brake shape: %s", text.c_str());
        return false;
    }
    if (category == ConstsTypeCategory::transport) {
        if (parse_shape_name(TRANSPORT_SHAPES, text, transport_shape)) {
            return true;
        }
        job.add_error_formatted("unknown transport shape: %s", text.c_str());
        return false;
    }
    job.add_error("shape only allowed in brake or transport");
    return false;
}

bool ConstsType::parse_property(engine::JobState& job, engine::XMLTagElement const& element) {
    for (auto const& property : DOUBLE_PROPERTIES) {
        if (element.name == property.name) {
            return parse_double_property(job, element, *this, property);
        }
    }
    if (element.name == "shape") {
        return parse_shape_property(job, element);
    }
    if (element.name == "modules") {
        return parse_modules_property(job, element, *this);
    }
    if (element.name == "sub_segmentation") {
        return parse_bool_property(job, element, sub_segmentation_seen, sub_segmentation);
    }
    if (!element.has_name("long_segmentation")) {
        job.add_error_formatted("unknown property tag detected: %s", element.name.c_str());
        return false;
    }
    return parse_long_segmentation(job, element);
}
}
