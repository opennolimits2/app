#include "nolimits/editor_supports_import.hpp"

#include "engine/allege.hpp"
#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/add_beam_command.hpp"
#include "nolimits/commands/add_beam_node_command.hpp"
#include "nolimits/commands/add_footer_node_command.hpp"
#include "nolimits/commands/add_free_node_command.hpp"
#include "nolimits/commands/add_support_track_point_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/editor_import_export_commands.hpp"
#include "nolimits/park.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/supports_xml.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
constexpr std::int32_t NO_INDEX = -1;
constexpr std::uint32_t maximum_rail_connector_type = 0x10f;
constexpr std::int32_t prefab_connector_kind = 1;
constexpr std::int32_t unconnected_type = 1;
constexpr std::uint32_t maximum_connection_style = 3;
constexpr std::uint32_t maximum_base_style = 4;
constexpr std::uint32_t MAXIMUM_PARAMETER_INDEX = 2;

}

enum class Placement {
    outside,
    missing_coordinate,
    placed,
};

struct TrackPlacement {
    std::int32_t custom_track_index = NO_INDEX;
    double step_position = 0;
};

std::int32_t SupportsImportState::created_index(NLCommand* command) {
    return static_cast<ParkCommandWithIndex*>(command)->inserted_element_index();
}

bool SupportsImportState::take_new_identifier(engine::XMLTagElement* tag, std::string& identifier) const {
    if (!tag->get_attribute("id", identifier)) {
        return false;
    }
    if (identifier.empty()) {
        return false;
    }
    return nodes.find(identifier) == nodes.end();
}

Placement SupportsImportState::locate_on_track(engine::XMLTagElement* tag, TrackPlacement& placement) {
    auto custom_track_index = NO_INDEX;
    auto const found_index = tag->get_int32_attribute("custom_track_index", custom_track_index);
    placement.custom_track_index = custom_track_index;
    if (!(found_index && custom_track_index >= 0)) {
        return Placement::outside;
    }
    auto const track_count = coaster->custom_tracks.size();
    if (custom_track_index >= static_cast<std::int32_t>(track_count)) {
        return Placement::outside;
    }
    auto* const track = coaster->custom_track_at(custom_track_index);
    auto const total_length = track->trace_length(TrackTrace::center);
    double center = 0.0;
    if (!tag->get_double_attribute("center_rails_coord", center)) {
        return Placement::missing_coordinate;
    }
    if (!(center >= 0.0)) {
        return Placement::outside;
    }
    if (!(center <= total_length)) {
        return Placement::outside;
    }
    auto const coord = track->step_coord_from_distance(TrackTrace::center, center, nullptr, nullptr);
    placement.step_position = track->vertex_span_position_from_step_coord(coord);
    return Placement::placed;
}

void SupportsImportState::import_temporary_free_nodes(engine::XMLTagElement* tag) {
    auto subnodes = tag->tag_elements("subnode");
    std::string identifier;
    while (auto* const subnode = subnodes.next()) {
        if (!take_new_identifier(subnode, identifier)) {
            continue;
        }
        engine::Vector3<float> position;
        if (!subnode->get_tag_vector3("pos", position)) {
            continue;
        }
        SupportFlag const slot_bits{};
        auto const command = AddFreeNodeCommand::create(park, coaster_index, &position, &slot_bits, false);
        editor->execute_command(job, command.get());
        auto const index = created_index(command.get());
        ASSERT(index != NO_INDEX);
        auto* const node = checked_support_element(supports->free_nodes, static_cast<std::size_t>(index));
        nodes.try_emplace(identifier, node);
        temporary_nodes.push_back(node);
    }
}

void SupportsImportState::import_free_node(engine::XMLTagElement* tag) {
    std::string identifier;
    if (!take_new_identifier(tag, identifier)) {
        return;
    }
    engine::Vector3<float> position;
    if (!tag->get_tag_vector3("pos", position)) {
        return;
    }
    SupportFlag const slot_bits{};
    auto const command = AddFreeNodeCommand::create(park, coaster_index, &position, &slot_bits, false);
    editor->execute_command(job, command.get());
    auto const index = created_index(command.get());
    ASSERT(index != NO_INDEX);
    auto* const node = checked_support_element(supports->free_nodes, static_cast<std::size_t>(index));
    nodes.try_emplace(identifier, node);
}

void SupportsImportState::import_footer_node(engine::XMLTagElement* tag) {
    std::string identifier;
    if (!take_new_identifier(tag, identifier)) {
        return;
    }
    engine::Vector3<float> position;
    if (!tag->get_tag_vector3("pos", position)) {
        return;
    }
    SupportFlag flags{};
    std::uint32_t color = 0xff000000;
    double value = 0.0;
    auto const found_rotation = tag->get_tag_double("rotation", value);
    auto const rotation = found_rotation ? static_cast<float>(value) : 0.0f;
    auto const found_height = tag->get_tag_double("height_above_terrain", value);
    auto const height_offset = found_height ? static_cast<float>(value) : 0.0f;
    std::int32_t connection = 0;
    auto const found_connection = tag->get_int32_attribute("contype", connection);
    auto const connection_style = found_connection && static_cast<std::uint32_t>(connection) < maximum_connection_style ? connection : 0;
    std::int32_t base = 0;
    auto const found_base = tag->get_int32_attribute("basetype", base);
    read_support_flags(tag, &flags, &color);
    auto const base_style = found_base && static_cast<std::uint32_t>(base) < maximum_base_style ? base : 0;
    SupportFlag const slot_bits = flags;
    auto const command = AddFooterNodeCommand::create(park, coaster_index, &position, rotation, height_offset,
                                                        static_cast<FooterType>(base_style), static_cast<FooterConnectionStyle>(connection_style),
                                                        static_cast<std::int32_t>(color), &slot_bits, false);
    editor->execute_command(job, command.get());
    auto const index = created_index(command.get());
    ASSERT(index != NO_INDEX);
    auto* const node = checked_support_element(supports->footer_nodes, static_cast<std::size_t>(index));
    nodes.try_emplace(identifier, node);
}

void SupportsImportState::import_rail_connector(engine::XMLTagElement* tag) {
    TrackPlacement placement;
    if (locate_on_track(tag, placement) != Placement::placed) {
        import_temporary_free_nodes(tag);
        return;
    }
    double size = 0.0;
    tag->get_double_attribute("size", size);
    std::int32_t type = 0;
    if (!tag->get_int32_attribute("type", type)) {
        return;
    }
    if (static_cast<std::uint32_t>(type) > maximum_rail_connector_type || type == unconnected_type) {
        return;
    }
    SupportFlag flags{};
    std::uint32_t color = 0xff000000;
    read_support_flags(tag, &flags, &color);
    auto const properties = flags;
    engine::IntrusivePointer<NLCommand> command;
    {
        engine::FilePath path;
        command = AddSupportTrackPointCommand::create(park, coaster_index, placement.custom_track_index, placement.step_position,
                                                        size, static_cast<std::uint32_t>(type),
                                                        static_cast<std::uint8_t>(support_prefab_properties(&properties)), color,
                                                        has_flag(flags, SupportFlag::dims_tunnel), &path, nullptr);
    }
    editor->execute_command(job, command.get());
    auto const point_index = created_index(command.get());
    ASSERT(point_index != NO_INDEX);
    auto* const track = coaster->custom_track_at(placement.custom_track_index);
    auto* const point = track->track_point(point_index);
    ASSERT(point != nullptr);
    auto* const support_point = point->as_support_track_point();
    ASSERT(support_point != nullptr);
    auto* const connector = support_point->rail_connector.get();
    ASSERT(connector != nullptr);
    auto subnodes = tag->tag_elements("subnode");
    std::string identifier;
    for (std::int32_t index = 0; auto* const subnode = subnodes.next(); ++index) {
        if (!subnode->get_attribute("id", identifier)) {
            continue;
        }
        if (identifier.empty()) {
            continue;
        }
        if (nodes.find(identifier) != nodes.end()) {
            continue;
        }
        if (index >= connector->used_support_node_count) {
            continue;
        }
        auto* const rail_node = connector->support_node(index, true);
        nodes.try_emplace(identifier, rail_node);
    }
}

void SupportsImportState::import_prefab(engine::XMLTagElement* tag, std::int32_t nesting) {
    std::string path_text;
    TrackPlacement placement;
    auto const located = locate_on_track(tag, placement);
    if (located == Placement::missing_coordinate) {
        return;
    }
    if (located == Placement::outside) {
        if (nesting != 0) {
            return;
        }
        auto* const atomization = tag->find_tag_element("atomization");
        if (atomization == nullptr) {
            return;
        }
        auto* const supports_tag = atomization->find_tag_element("supports");
        if (supports_tag == nullptr) {
            return;
        }
        import_support_tags(supports_tag, 0);
        return;
    }
    if (!tag->get_attribute("path", path_text)) {
        return;
    }
    if (path_text.empty()) {
        return;
    }
    engine::FilePath file(path_text);
    if (file.text[0] == '/') {
        return;
    }
    if (file.protocol_separator() == NO_INDEX) {
        return;
    }
    if (!file.has_protocol("intern")) {
        return;
    }
    SupportFlag flags{};
    std::uint32_t color = 0xff000000;
    read_support_flags(tag, &flags, &color);
    std::array<double, 3> parameters = {};
    auto parameter_tags = tag->tag_elements("param");
    while (auto* const parameter = parameter_tags.next()) {
        double value = 0.0;
        std::int32_t index;
        if (!parameter->get_int32_attribute("index", index)) {
            continue;
        }
        auto const found_value = parameter->get_double_attribute("value", value);
        if (found_value && value != 0.0 && static_cast<std::uint32_t>(index) <= MAXIMUM_PARAMETER_INDEX) {
            parameters[static_cast<std::size_t>(index)] = value;
        }
    }
    auto const properties = flags;
    auto const command = AddSupportTrackPointCommand::create(
        park, coaster_index, placement.custom_track_index, placement.step_position, 0.0, prefab_connector_kind,
        static_cast<std::uint8_t>(support_prefab_properties(&properties)), color, has_flag(flags, SupportFlag::dims_tunnel), &file,
        &parameters);
    editor->execute_command(job, command.get());
}

void SupportsImportState::import_support_beam(engine::XMLTagElement* tag) {
    std::string identifier;
    SupportNode* start = nullptr;
    if (tag->get_attribute("start", identifier) && !identifier.empty()) {
        auto const found = nodes.find(identifier);
        if (found != nodes.end()) {
            start = found->second;
        }
    }
    if (!tag->get_attribute("end", identifier)) {
        return;
    }
    if (identifier.empty()) {
        return;
    }
    auto const found_end = nodes.find(identifier);
    if (found_end == nodes.end() || start == nullptr) {
        return;
    }
    auto* const end = found_end->second;
    if (end == nullptr || start == end) {
        return;
    }
    auto const start_handle = supports->to_handle(start);
    auto const end_handle = supports->to_handle(end);
    if (start_handle.type == SupportHandleType::none || end_handle.type == SupportHandleType::none) {
        return;
    }
    auto const start_position = std::find(temporary_nodes.begin(), temporary_nodes.end(), start);
    if (start_position != temporary_nodes.end()) {
        temporary_nodes.erase(start_position);
    }
    auto const end_position = std::find(temporary_nodes.begin(), temporary_nodes.end(), end);
    if (end_position != temporary_nodes.end()) {
        temporary_nodes.erase(end_position);
    }
    SupportBeamParameters parameters;
    parameters.start = start_handle;
    parameters.end = end_handle;
    std::int32_t type = 0;
    auto const found_type = tag->get_int32_attribute("type", type);
    parameters.type = found_type && type >= 1 && type <= 9 ? static_cast<BeamType>(type) : BeamType::pipe;
    double value = 0.0;
    auto found = tag->get_double_attribute("size1", value);
    parameters.size.x = found ? static_cast<float>(value) : 0.0f;
    found = tag->get_double_attribute("size2", value);
    parameters.size.y = found ? static_cast<float>(value) : 0.0f;
    found = tag->get_tag_double("rotation", value);
    parameters.rotation = found ? static_cast<float>(value) : 0.0f;
    found = tag->get_tag_double("start_extra_length", value);
    parameters.start_extension = found ? static_cast<float>(value) : 0.0f;
    found = tag->get_tag_double("end_extra_length", value);
    parameters.end_extension = found ? static_cast<float>(value) : 0.0f;
    found = tag->get_tag_double("offset_rel_x", value);
    parameters.beam_offset = found ? static_cast<float>(value) : 0.0f;
    found = tag->get_tag_double("offset_abs_y1", value);
    parameters.start_height_offset = found ? static_cast<float>(value) : 0.0f;
    found = tag->get_tag_double("offset_abs_y2", value);
    SupportFlag flags{};
    std::uint32_t color = 0xff000000;
    read_support_flags(tag, &flags, &color);
    parameters.end_height_offset = found ? static_cast<float>(value) : 0.0f;
    parameters.flags = flags;
    parameters.color = static_cast<std::int32_t>(color);
    auto const command = AddBeamCommand::create(park, coaster_index, &parameters, true, false);
    editor->execute_command(job, command.get());
    auto const beam_index = created_index(command.get());
    if (beam_index == NO_INDEX) {
        return;
    }
    auto* const beam = checked_support_element(supports->beams, static_cast<std::size_t>(beam_index));
    ASSERT(beam != nullptr);
    auto const beam_handle = supports->to_handle(beam);
    auto beam_nodes = tag->tag_elements("beamnode");
    while (auto* const beam_node_tag = beam_nodes.next()) {
        if (!take_new_identifier(beam_node_tag, identifier)) {
            continue;
        }
        double position = 0.0;
        if (!beam_node_tag->get_double_attribute("pos", position)) {
            continue;
        }
        std::int32_t node_type = 0;
        auto const found_node_type = beam_node_tag->get_int32_attribute("type", node_type);
        if (!(found_node_type && static_cast<std::uint32_t>(node_type) <= static_cast<std::uint32_t>(BeamNodeType::ledger_bolts_special))) {
            continue;
        }
        auto const previous_count = beam->beam_nodes.size();
        auto const node_command =
            AddBeamNodeCommand::create(park, coaster_index, &beam_handle, static_cast<float>(position), static_cast<BeamNodeType>(node_type));
        editor->execute_command(job, node_command.get());
        if (static_cast<std::uint32_t>(previous_count + 1) == static_cast<std::uint32_t>(beam->beam_nodes.size())) {
            auto const node_position = static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(previous_count)));
            ASSERT_VECTOR_INDEX(node_position, beam->beam_nodes.size());
            nodes.try_emplace(identifier, beam->beam_nodes[node_position].get());
        }
    }
}

void SupportsImportState::import_support_tags(engine::XMLTagElement* tag, std::int32_t nesting) {
    engine::XMLTagIterator children{.position = tag->children.data(), .end = tag->children.data() + tag->children.size(), .name = nullptr};
    while (auto* const child = children.next()) {
        if (child->name == "freenode") {
            import_free_node(child);
        } else if (child->name == "footernode") {
            import_footer_node(child);
        } else if (child->name == "rasc") {
            import_rail_connector(child);
        } else if (child->name == "prefab") {
            import_prefab(child, nesting);
        } else if (child->name == "beam") {
            import_support_beam(child);
        }
    }
}

}
