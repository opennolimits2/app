#include "nolimits/supports_xml.hpp"

#include "engine/text_format.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_beams_build.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
constexpr std::array<char const*, 4> LOD_NAMES = {"high", "medium", "low", "lowest"};
constexpr std::uint32_t absolute_roll_result = 1;
constexpr std::size_t LOD_NAME_COUNT = 4;

std::string next_identifier(SupportXmlIdentifiers const& identifiers) {
    std::string identifier;
    engine::format_text(identifier, "%d", static_cast<std::int32_t>(identifiers.size()));
    return identifier;
}
}

void write_support_flags(engine::XMLTagElement* tag, SupportFlag const* flags, std::uint32_t color) {
    auto copy = *flags;
    switch (support_prefab_properties(&copy)) {
        case 0:
            tag->add_color_tag("colormode_custom", false, color);
            break;
        case 2:
            tag->add_tag_element("colormode_handrails");
            break;
        case 3:
            tag->add_tag_element("colormode_catwalk");
            break;
        case 4:
            tag->add_tag_element("colormode_mainspine");
            break;
        case 5:
            tag->add_tag_element("colormode_unpaintedmetal");
            break;
        default:
            break;
    }
    copy = *flags;
    if (roll_mode_is_absolute(&copy) == absolute_roll_result) {
        tag->add_tag_element("vertical");
    }
    auto const lod = (static_cast<std::uint32_t>(*flags) & 0xff) >> 1 & 7;
    if (lod - 1 < LOD_NAME_COUNT) {
        tag->add_tag_with_text("lod", LOD_NAMES[static_cast<std::int8_t>(lod - 1)]);
    }
    if (has_flag(*flags, SupportFlag::generated)) {
        tag->add_tag_element("generated");
    }
    if (has_flag(*flags, SupportFlag::open_start_cap)) {
        tag->add_tag_element("open_start_cap");
    }
    if (has_flag(*flags, SupportFlag::open_end_cap)) {
        tag->add_tag_element("open_end_cap");
    }
    if (has_flag(*flags, SupportFlag::open_caps_for_lods)) {
        tag->add_tag_element("open_caps_for_lods");
    }
    if (has_flag(*flags, SupportFlag::dims_tunnel)) {
        tag->add_tag_element("dim_tunnel");
    }
    if (has_flag(*flags, SupportFlag::display_bolts)) {
        tag->add_tag_element("display_bolts");
    }
}

void read_support_flags(engine::XMLTagElement const* tag, SupportFlag* flags, std::uint32_t* color) {
    *flags = SupportFlag{};
    std::uint32_t color_mode = 0;
    if (!tag->get_tag_color("colormode_custom", *color)) {
        if (tag->has_tag_element("colormode_catwalk")) {
            color_mode = 3;
        } else if (tag->has_tag_element("colormode_handrails")) {
            color_mode = 2;
        } else if (tag->has_tag_element("colormode_mainspine")) {
            color_mode = 4;
        } else {
            color_mode = tag->has_tag_element("colormode_unpaintedmetal") ? 5 : 1;
        }
    }
    *flags |= support_flags_from_properties(color_mode);
    *flags = with_flag(*flags, SupportFlag::absolute_roll, tag->has_tag_element("vertical"));
    std::string lod_text;
    std::int32_t lod = 0;
    if (tag->get_tag_text("lod", lod_text)) {
        if (lod_text == LOD_NAMES[0]) {
            lod = 1;
        } else if (lod_text == LOD_NAMES[1]) {
            lod = 2;
        } else if (lod_text == LOD_NAMES[2]) {
            lod = 3;
        } else if (lod_text == LOD_NAMES[3]) {
            lod = 4;
        }
    }
    *flags |= support_flags_from_lod(lod);
    if (tag->has_tag_element("generated")) {
        *flags |= SupportFlag::generated;
    }
    if (tag->has_tag_element("open_start_cap")) {
        *flags |= SupportFlag::open_start_cap;
    }
    if (tag->has_tag_element("open_end_cap")) {
        *flags |= SupportFlag::open_end_cap;
    }
    if (tag->has_tag_element("open_caps_for_lods")) {
        *flags |= SupportFlag::open_caps_for_lods;
    }
    if (tag->has_tag_element("dim_tunnel")) {
        *flags |= SupportFlag::dims_tunnel;
    }
    if (tag->has_tag_element("display_bolts")) {
        *flags |= SupportFlag::display_bolts;
    }
}

void SupportFreeNode::export_xml(SupportXmlIdentifiers& identifiers, engine::XMLTagElement* parent) {
    auto* const tag = parent->add_tag_element("freenode");
    auto const identifier = next_identifier(identifiers);
    tag->add_attribute("id", identifier);
    identifiers.emplace(this, identifier);
    tag->add_tag_vector3("pos", free_position);
}

void SupportFooterNode::export_xml(SupportXmlIdentifiers& identifiers, engine::XMLTagElement* parent) {
    auto* const tag = parent->add_tag_element("footernode");
    auto const identifier = next_identifier(identifiers);
    identifiers.emplace(this, identifier);
    tag->add_attribute("id", identifier);
    tag->add_int32_attribute("contype", static_cast<std::int32_t>(connection_style));
    tag->add_int32_attribute("basetype", static_cast<std::int32_t>(footer_type));
    tag->add_tag_vector3("pos", footer_position);
    tag->add_tag_with_double("rotation", static_cast<double>(rotation));
    tag->add_tag_with_double("height_above_terrain", static_cast<double>(height_offset));
    auto const footer_flags = flags;
    write_support_flags(tag, &footer_flags, static_cast<std::uint32_t>(color_index));
}

void export_support_rail_connector(SupportXmlIdentifiers& identifiers, engine::XMLTagElement* parent, SupportRailConnector* connector,
                                   double center_rails_coord, std::int32_t custom_track_index) {
    auto* const tag = parent->add_tag_element("rasc");
    tag->add_int32_attribute("type", connector->kind);
    tag->add_double_attribute("center_rails_coord", center_rails_coord);
    tag->add_int32_attribute("custom_track_index", custom_track_index);
    if (connector->size != 0.0) {
        tag->add_double_attribute("size", connector->size);
    }
    auto const node_count = connector->used_support_node_count;
    for (std::int32_t index = 0; index < node_count; ++index) {
        auto* const node = connector->support_node(index, true);
        if (node == nullptr) {
            continue;
        }
        auto* const node_tag = tag->add_tag_element("subnode");
        auto const identifier = next_identifier(identifiers);
        identifiers.emplace(node, identifier);
        node_tag->add_attribute("id", identifier);
        SupportBeamFrames frames;
        auto const position = node->position(&frames);
        node_tag->add_tag_vector3("pos", position);
    }
    auto const flags = connector->flags;
    write_support_flags(tag, &flags, static_cast<std::uint32_t>(connector->color_index));
}

void export_support_beam(SupportXmlIdentifiers& identifiers, engine::XMLTagElement* parent, SupportBeam* beam) {
    std::string start_identifier;
    std::string end_identifier;
    auto const start = identifiers.find(beam->start_node);
    if (start != identifiers.end()) {
        start_identifier = start->second;
    }
    auto const end = identifiers.find(beam->end_node);
    if (end != identifiers.end()) {
        end_identifier = end->second;
    }
    if (start_identifier.empty() || end_identifier.empty()) {
        return;
    }
    auto* const tag = parent->add_tag_element("beam");
    tag->add_attribute("start", start_identifier);
    tag->add_attribute("end", end_identifier);
    tag->add_int32_attribute("type", static_cast<std::int32_t>(beam->type));
    if (beam->size.x != 0.0f) {
        tag->add_double_attribute("size1", static_cast<double>(beam->size.x));
    }
    if (beam->size.y != 0.0f) {
        tag->add_double_attribute("size2", static_cast<double>(beam->size.y));
    }
    if (beam->roll != 0.0f) {
        tag->add_tag_with_double("rotation", static_cast<double>(beam->roll));
    }
    if (beam->start_extension != 0.0f) {
        tag->add_tag_with_double("start_extra_length", static_cast<double>(beam->start_extension));
    }
    if (beam->end_extension != 0.0f) {
        tag->add_tag_with_double("end_extra_length", static_cast<double>(beam->end_extension));
    }
    if (beam->offset.x != 0.0f) {
        tag->add_tag_with_double("offset_rel_x", static_cast<double>(beam->offset.x));
    }
    if (beam->start_height_offset != 0.0f) {
        tag->add_tag_with_double("offset_abs_y1", static_cast<double>(beam->start_height_offset));
    }
    if (beam->end_height_offset != 0.0f) {
        tag->add_tag_with_double("offset_abs_y2", static_cast<double>(beam->end_height_offset));
    }
    auto const flags = beam->flags;
    write_support_flags(tag, &flags, static_cast<std::uint32_t>(beam->color_index));
    for (auto const& beam_node : beam->beam_nodes) {
        auto* const node = beam_node.get();
        auto* const node_tag = tag->add_tag_element("beamnode");
        auto const identifier = next_identifier(identifiers);
        identifiers.emplace(node, identifier);
        node_tag->add_attribute("id", identifier);
        node_tag->add_double_attribute("pos", static_cast<double>(node->relative_position));
        node_tag->add_int32_attribute("type", static_cast<std::int32_t>(node->node_type));
    }
}
}
