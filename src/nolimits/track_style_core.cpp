#include "nolimits/track_style.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/style_xml_flags.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
constexpr std::int32_t MAXIMUM_RASC_TIE_INTERSECTION_LENGTHS = 10;
}

TrackStyleCore::TrackStyleCore() {
    track_width = 1.0;
    cross_tie_open_end_margin = 0.025;
    spine_open_end_margin = 0.025;
    piece_spacings.fill(12.0);
    cross_tie_run_step = 0.03;
    chain_lift_motor_sound_type = LiftMotorSoundType::standard;
    visible_color_fields = 0xff;
    data_folder.clear();
    reset_spine_types();
    reset_object_paths();
    rasc_tie_intersection_length_count = 0;
}

void TrackStyleCore::parse(engine::JobState const*, engine::XMLTagElement const& element) {
    std::string text;
    auto data_folders = element.tag_elements("datafolder");
    if (auto* const data_folder_tag = data_folders.next()) {
        data_folder_tag->get_text(text);
        data_folder.set_text(text.c_str());
    }
    read_flag(element, "inverted", inverted);
    read_flag(element, "newspecular", new_specular);
}

TrackStyleSpineType const* TrackStyleCore::enabled_spine_type(std::uint32_t index) const {
    if (index > 7) {
        return nullptr;
    }
    auto const& spine_type = spine_types[index];
    return !spine_type.enabled ? nullptr : &spine_type;
}

char const* TrackStyleCore::spine_color_scheme_name(std::uint32_t index) const {
    if (index > 7) {
        return nullptr;
    }
    auto const& name = spine_color_scheme_names[index].text;
    return name.empty() ? nullptr : name.c_str();
}

void TrackStyleCore::reset_spine_types() {
    for (auto& spine_type : spine_types) {
        spine_type.reset();
        spine_type.enabled = false;
    }
}

void TrackStyleCore::reset_object_paths() {
    for (auto& object_path : spine_color_scheme_names) {
        object_path.text.clear();
    }
}

void TrackStyleCore::set_spine_color_scheme(std::uint32_t index, char const* name) {
    if (index >= spine_color_scheme_names.size()) {
        engine::throw_runtime_exception("invalid spine color scheme index");
    }
    auto& scheme_name = spine_color_scheme_names[index];
    scheme_name.text.clear();
    if (name == nullptr || name[0] == '\0') {
        return;
    }
    scheme_name.text.assign(name);
}

TrackStyleSpineType* TrackStyleCore::set_spine_type(std::uint32_t index, char const* name) {
    if (index >= spine_types.size()) {
        engine::throw_runtime_exception("invalid spine type index");
    }
    auto& spine_type = spine_types[index];
    spine_type.reset();
    spine_type.enabled = true;
    spine_type.name.text.assign(name == nullptr ? "" : name);
    return &spine_type;
}

engine::Vector3<double> TrackStyleCore::rasc_tie_intersection_length(RailConnectorPlacementType identifier) const {
    for (std::int32_t index = 0; index < rasc_tie_intersection_length_count; ++index) {
        auto const& entry = rasc_tie_intersection_lengths[static_cast<std::size_t>(index)];
        if (entry.identifier == identifier) {
            return {entry.tie_length, entry.brake_and_transport_length, entry.catwalk_length};
        }
    }
    return {0, 0, 0};
}

void TrackStyleCore::set_rasc_tie_intersection_length(RailConnectorPlacementType identifier, double tie_length, double brake_and_transport_length, double catwalk_length) {
    auto const count = rasc_tie_intersection_length_count;
    for (std::int32_t index = 0; index < count; ++index) {
        auto& entry = rasc_tie_intersection_lengths[static_cast<std::size_t>(index)];
        if (entry.identifier != identifier) {
            continue;
        }
        if (!(tie_length <= 0) || !(brake_and_transport_length <= 0) || !(catwalk_length <= 0)) {
            entry.tie_length = tie_length;
            entry.brake_and_transport_length = brake_and_transport_length;
            entry.catwalk_length = catwalk_length;
            return;
        }
        rasc_tie_intersection_length_count = count - 1;
        entry = rasc_tie_intersection_lengths[static_cast<std::size_t>(count - 1)];
        return;
    }
    if (tie_length <= 0 && brake_and_transport_length <= 0 && catwalk_length <= 0) {
        return;
    }
    ASSERT(count < MAXIMUM_RASC_TIE_INTERSECTION_LENGTHS);
    rasc_tie_intersection_length_count = count + 1;
    auto& entry = rasc_tie_intersection_lengths[static_cast<std::size_t>(count)];
    entry.identifier = identifier;
    entry.tie_length = tie_length;
    entry.brake_and_transport_length = brake_and_transport_length;
    entry.catwalk_length = catwalk_length;
}
}
