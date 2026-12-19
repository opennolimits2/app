#include "nolimits/special_track_parameters.hpp"

#include "engine/job_state.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/style_xml_flags.hpp"
#include "nolimits/track_style.hpp"

#include <cmath>
#include <string>

namespace nolimits {

namespace {

constexpr double MINIMUM_CHAIN_DIMENSION = 0.01;
constexpr double MINIMUM_SPECIAL_RADIUS = 0.1;

double switch_angle_in_radians(double degrees) {
    return degrees > 1.0 ? engine::radians(std::fmin(degrees, 89.0)) : engine::radians(1.0);
}

void read_switch_angle(engine::XMLTagElement const& element, char const* name, double& angle) {
    auto degrees = 0.0;
    if (element.get_tag_double(name, degrees)) {
        angle = switch_angle_in_radians(degrees);
    }
}

void read_minimum(engine::XMLTagElement const& element, char const* name, double& value, double minimum) {
    if (element.get_tag_double(name, value)) {
        value = engine::propagating_maximum(value, minimum);
    }
}

void read_object_path(engine::XMLTagElement const& element, char const* name, engine::FilePath& path, std::string& text) {
    if (element.get_tag_text(name, text)) {
        path.set_text(text.c_str());
    }
}

}

void ChainParameters::parse(engine::JobState const*, engine::XMLTagElement const& element) {
    chain_x = 0.12;
    chain_y = 0;
    chain_width = 0.15;
    chain_relative_cover_width = 0.4;
    antiroll_x = -0.12;
    antiroll_y = 0;
    antiroll_width = 0.1;
    antiroll_height = 0.1;
    gear_diameter = 0.6;
    base_plate_width = 0.1;
    base_plate_height = 0.01;
    base_plate_x = 0;
    base_plate_y = 0;
    inverted = false;
    double_antiroll = false;
    cover_antiroll = false;
    antiroll_skip_left_when_tire = false;
    antiroll_skip_right_when_tire = false;
    has_base_plate = false;
    antiroll_back_sound = AntirollBackSound::none;
    element.get_tag_double("chainx", chain_x);
    element.get_tag_double("chainy", chain_y);
    read_minimum(element, "chainw", chain_width, MINIMUM_CHAIN_DIMENSION);
    if (element.get_tag_double("chainrelcoverw", chain_relative_cover_width)) {
        chain_relative_cover_width = chain_relative_cover_width > 0 ? std::fmin(chain_relative_cover_width, 1.0) : 0.0;
    }
    element.get_tag_double("antirollx", antiroll_x);
    element.get_tag_double("antirolly", antiroll_y);
    read_minimum(element, "antirollw", antiroll_width, MINIMUM_CHAIN_DIMENSION);
    read_minimum(element, "antirollh", antiroll_height, MINIMUM_CHAIN_DIMENSION);
    read_minimum(element, "geardiameter", gear_diameter, MINIMUM_CHAIN_DIMENSION);
    read_flag(element, "inverted", inverted);
    read_flag(element, "doubleantiroll", double_antiroll);
    read_flag(element, "coverantiroll", cover_antiroll);
    auto skip_when_tire = false;
    if (element.get_tag_bool("antirollskipwhentire", skip_when_tire)) {
        antiroll_skip_left_when_tire = skip_when_tire;
        antiroll_skip_right_when_tire = skip_when_tire;
    }
    read_flag(element, "antirollskipleftwhentire", antiroll_skip_left_when_tire);
    read_flag(element, "antirollskiprightwhentire", antiroll_skip_right_when_tire);
    std::string sound;
    if (element.get_tag_text("antirollbacksound", sound)) {
        if (engine::compare_case_insensitive(sound.c_str(), "bobsled") == 0) {
            antiroll_back_sound = AntirollBackSound::bobsled;
        } else if (engine::compare_case_insensitive(sound.c_str(), "corkscrew") == 0) {
            antiroll_back_sound = AntirollBackSound::corkscrew;
        } else if (engine::compare_case_insensitive(sound.c_str(), "hybrid") == 0) {
            antiroll_back_sound = AntirollBackSound::hybrid;
        }
    }
    auto const* const base_plate = element.find_tag_element("baseplate");
    if (base_plate == nullptr) {
        return;
    }
    has_base_plate = true;
    base_plate->get_tag_double("x", base_plate_x);
    base_plate->get_tag_double("y", base_plate_y);
    base_plate->get_tag_double("w", base_plate_width);
    base_plate->get_tag_double("h", base_plate_height);
}

void SpecialTrackParameters::parse(engine::JobState const*, engine::XMLTagElement const& element) {
    std::string text;
    reset();
    read_minimum(element, "shiftdistance", shift_distance, 0.0);
    element.get_tag_double("secondcrosstieshearfactor", second_cross_tie_shear_factor);
    read_switch_angle(element, "switchonesidedangle", switch_one_sided_angle);
    read_switch_angle(element, "switchtwosidedangle", switch_two_sided_angle);
    read_minimum(element, "switchonesidedradius", switch_one_sided_radius, MINIMUM_SPECIAL_RADIUS);
    read_minimum(element, "switchtwosidedradius", switch_two_sided_radius, MINIMUM_SPECIAL_RADIUS);
    read_flag(element, "vertswitchobjectsinverted", vert_switch_objects_inverted);
    read_flag(element, "horzdualswitchobjectinverted", horz_dual_switch_object_inverted);
    element.get_tag_double("vertrotationcenteroffsety", vert_rotation_center_offset_y);
    read_object_path(element, "horzdualswitchobject", horz_dual_switch_object, text);
    read_object_path(element, "vertdualswitchobject", vert_dual_switch_object, text);
    read_object_path(element, "vertsingleleftswitchobject", vert_single_left_switch_object, text);
    read_object_path(element, "vertsinglerightswitchobject", vert_single_right_switch_object, text);
    read_object_path(element, "horzsingleleftswitchobject", horz_single_left_switch_object, text);
    if (auto const* const horz_single_right = element.find_tag_element_of_name("horzsinglerightswitchobject")) {
        if (horz_single_right->get_text(text)) {
            horz_single_right_switch_object.set_text(text.c_str());
        }
        bool value = mirrored;
        if (horz_single_right->get_bool_attribute("mirrored", value)) {
            mirrored = value;
        }
    }
    read_flag(element, "canswitchtrackshiftleftright", can_switch_track_shift_left_right);
    read_flag(element, "canswitchtrackshiftothers", can_switch_track_shift_others);
    read_flag(element, "canswitchtrackrotateleftrighthorz", can_switch_track_rotate_left_right_horz);
    read_flag(element, "canswitchtrackrotateleftrightvert", can_switch_track_rotate_left_right_vert);
    read_flag(element, "canswitchtrackrotateothersvert", can_switch_track_rotate_others_vert);
    read_flag(element, "canswitchtrackrotateothershorz", can_switch_track_rotate_others_horz);
}

}
