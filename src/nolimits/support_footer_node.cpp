#include "nolimits/supports.hpp"

#include "engine/angle.hpp"
#include "engine/intersection.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_point.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
void SupportFooterNode::refresh_placed_frame() {
    frame.set_rotation_around_y(-rotation);
    frame.rows[0][3] = footer_position.x;
    frame.rows[1][3] = footer_position.y;
    frame.rows[2][3] = footer_position.z;
    placed_position = footer_position;
}

namespace {
constexpr auto FOOTER_SIZE = 1.0f;
}

engine::Vector3<float> SupportFooterNode::position(SupportBeamFrames*) const {
    return placed_position;
}

void SupportFooterNode::update_placement() {
    Terrain const* terrain = nullptr;
    if (owner_supports != nullptr && owner_supports->coaster != nullptr && owner_supports->coaster->park != nullptr) {
        terrain = owner_supports->coaster->park->terrain.get();
    }
    if (terrain != nullptr) {
        auto minimum = 0.0f;
        auto maximum = 0.0f;
        terrain->footer_ground_height_range(false, false, &minimum, &maximum, footer_position.x, footer_position.z, FOOTER_SIZE, rotation);
        auto const height = maximum + height_offset;
        ground_height = minimum;
        above_ground = height > minimum + -2.0f;
        footer_position.y = height;
    }
    frame.set_rotation_around_y(-rotation);
    frame = frame.with_translation(footer_position);
    placed_position = footer_position;
}

void SupportFooterNode::set_footer_type(FooterType type) {
    if (footer_type == type) {
        return;
    }
    footer_type = type;
    frame.set_rotation_around_y(-rotation);
    frame = frame.with_translation(footer_position);
    placed_position = footer_position;
}

void SupportFooterNode::set_connection_style(FooterConnectionStyle style) {
    if (connection_style == style) {
        return;
    }
    connection_style = style;
    frame.set_rotation_around_y(-rotation);
    frame = frame.with_translation(footer_position);
    placed_position = footer_position;
}

void SupportFooterNode::set_height_offset(float offset) {
    constexpr auto OFFSET_LIMIT = 550.0f;
    auto const limited = std::fmin(offset, OFFSET_LIMIT);
    height_offset = offset > -OFFSET_LIMIT ? limited : -OFFSET_LIMIT;
    update_placement();
}

void SupportFooterNode::set_rotation(float angle) {
    rotation = static_cast<float>(engine::wrap_radians(static_cast<double>(angle), true));
    update_placement();
}

float SupportFooterNode::ground_state(Terrain const* terrain, bool* above_ground_result, float* ground_height_result) const {
    auto minimum = 0.0f;
    auto maximum = 0.0f;
    terrain->footer_ground_height_range(false, false, &minimum, &maximum, footer_position.x, footer_position.z, FOOTER_SIZE, rotation);
    auto const height = maximum + height_offset;
    *ground_height_result = minimum;
    *above_ground_result = height > minimum + -2.0f;
    return height;
}

SupportFooterNode::SupportFooterNode(Supports* supports, engine::Vector3<float> const& position, FooterType type, FooterConnectionStyle style,
                                         std::uint32_t color, SupportFlag node_flags, float angle, float offset)
    : owner_supports(supports),
      footer_position(position),
      rotation(static_cast<float>(engine::wrap_radians(static_cast<double>(angle), true))),
      height_offset(offset),
      footer_type(type),
      connection_style(style) {
    flags = node_flags;
    color_index = static_cast<std::int32_t>(color);
    update_placement();
}

SupportFooterNode const* SupportFooterNode::query_as_footer_node() const {
    return this;
}

SelectableSupportComponent const* SupportFooterNode::query_selectable_component() const {
    return this;
}

ColorableSupportComponent const* SupportFooterNode::query_colorable_component() const {
    return this;
}

Support const* SupportFooterNode::as_support() const {
    return this;
}

void SupportFooterNode::set_position(engine::Vector3<float> const& position) {
    footer_position = position;
    update_placement();
}
}
