#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct Park;

namespace support_property_change {
inline constexpr std::uint32_t beam_type = 0x1;
inline constexpr std::uint32_t BEAM_SIZE_X = 0x2;
inline constexpr std::uint32_t BEAM_SIZE_Y = 0x4;
inline constexpr std::uint32_t beam_node_type = 0x20;
inline constexpr std::uint32_t FOOTER_ROTATION = 0x40;
inline constexpr std::uint32_t FOOTER_HEIGHT_OFFSET = 0x80;
inline constexpr std::uint32_t footer_connection_style = 0x100;
inline constexpr std::uint32_t footer_base_style = 0x200;
inline constexpr std::uint32_t PREFAB_PATH = 0x400;
inline constexpr std::uint32_t BEAM_ROTATION = 0x800;
inline constexpr std::uint32_t ABSOLUTE_ROLL = 0x1000;
inline constexpr std::uint32_t NO_START_CAP = 0x2000;
inline constexpr std::uint32_t NO_END_CAP = 0x4000;
inline constexpr std::uint32_t NO_CAPS_FOR_LODS = 0x8000;
inline constexpr std::uint32_t beam_lod_priority = 0x10000;
inline constexpr std::uint32_t START_EXTENSION = 0x20000;
inline constexpr std::uint32_t END_EXTENSION = 0x40000;
inline constexpr std::uint32_t BEAM_OFFSET = 0x80000;
inline constexpr std::uint32_t START_HEIGHT_OFFSET = 0x100000;
inline constexpr std::uint32_t END_HEIGHT_OFFSET = 0x200000;
inline constexpr std::uint32_t DISPLAY_SCREWS = 0x400000;
inline constexpr std::uint32_t DIMS_TUNNEL = 0x800000;
inline constexpr std::uint32_t FREE_NODE_X = 0x8000000;
inline constexpr std::uint32_t FREE_NODE_Y = 0x10000000;
inline constexpr std::uint32_t FREE_NODE_Z = 0x20000000;
}

struct SupportProperties {
    std::array<double, 3> parameters = {};
    engine::FilePath prefab_path;
    std::int32_t color = -1;
    float beam_rotation = 0;
    engine::Vector2<float> beam_size = {.x = 0.4064f, .y = 0.4064f};
    float footer_rotation = 0;
    float footer_height_offset = 0.25f;
    float start_extension = 0;
    float end_extension = 0;
    float beam_offset = 0;
    float start_height_offset = 0;
    float end_height_offset = 0;
    engine::Vector3<float> free_node_position;
    bool absolute_roll = false;
    std::uint8_t color_mode = 1;
    BeamType beam_type = BeamType::pipe;
    BeamNodeType beam_node_type = BeamNodeType::standard_node;
    std::uint8_t beam_lod_priority = 0;
    FooterConnectionStyle footer_connection_style = FooterConnectionStyle::simple;
    FooterType footer_base_style = FooterType::steel_box;
    bool dims_tunnel = false;
    bool no_start_cap = false;
    bool no_end_cap = false;
    bool no_caps_for_lods = false;
    bool display_screws = false;
};

struct SupportPropertiesEntry {
    SupportHandle locator;
    SupportProperties previous;
    std::uint32_t changes = 0;

    template <typename Value, typename Stored, typename Apply>
    void exchange_property(std::uint32_t change_bit, Stored& stored, Value current, Value wanted, bool& changed, Apply apply);
    void undo_beam(SupportBeam* beam, bool& changed) const;
    void undo_rail_connector(SupportRailConnector* connector, bool& changed) const;
    void undo_footer(SupportFooterNode* footer, bool& changed) const;
    void undo_free_node(SupportFreeNode* free_node, bool& changed) const;
};

}
