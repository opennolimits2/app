#include "nolimits/support.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/section.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track_point.hpp"

#include <algorithm>
#include <cstdint>

namespace nolimits {
std::uint32_t Support::group() const {
    return (static_cast<std::uint32_t>(flags) >> 1) & 7;
}

std::uint32_t Support::main_color(CoasterStyleSettings const* style) const {
    auto const style_main_color = style->main_color;
    Support const* current = this;
    while (true) {
        if (auto const* const node = current->query_as_node(); node != nullptr) {
            auto const* const rail_node = node->query_as_rail_node();
            if (rail_node == nullptr) {
                return style_main_color;
            }
            auto const* const segment = rail_node->owner_segment();
            if (segment == nullptr || !segment->settings.overrides_main_color) {
                return style_main_color;
            }
            return segment->settings.main_color;
        }
        auto const* const beam = current->query_as_beam();
        if (beam == nullptr) {
            return style_main_color;
        }
        auto const* const start_node = beam->start_node;
        if (start_node != nullptr && start_node->query_as_rail_node() != nullptr) {
            current = start_node;
            continue;
        }
        auto const* const end_node = beam->end_node;
        if (end_node == nullptr || end_node->query_as_rail_node() == nullptr) {
            return style_main_color;
        }
        current = end_node;
    }
}

std::uint32_t Support::resolved_color(CoasterStyleSettings const* style, bool* unpainted_metal) const {
    *unpainted_metal = false;
    auto const properties = support_prefab_properties(&flags);
    switch (properties) {
    case 0: {
        auto const* const colorable = query_colorable_component();
        if (colorable == nullptr) {
            return style->support_color;
        }
        return static_cast<std::uint32_t>(colorable->color_index);
    }
    case 2:
        return style->handrails_color;
    case 3:
        return style->catwalk_color;
    case 4:
        return main_color(style);
    case 5:
        *unpainted_metal = true;
        return 0xffffffff;
    default:
        return style->support_color;
    }
}

ColorableSupportComponent const* Support::query_colorable_component() const {
    return nullptr;
}

SupportNode const* Support::query_as_node() const {
    return nullptr;
}

SupportBeam const* Support::query_as_beam() const {
    return nullptr;
}

SupportRailConnector const* Support::query_as_rail_connector() const {
    return nullptr;
}

SupportNode* Support::picked_node() {
    auto* const node = const_cast<SupportNode*>(query_as_node());
    if (node != nullptr) {
        return node;
    }
    auto* const connector = const_cast<SupportRailConnector*>(query_as_rail_connector());
    if (connector == nullptr) {
        return nullptr;
    }
    if (connector->used_support_node_count != 1) {
        return nullptr;
    }
    auto* const rail_node = connector->support_node(0, true);
    if (rail_node == nullptr) {
        return nullptr;
    }
    return rail_node;
}

void Support::set_properties(std::uint32_t properties) {
    flags = (flags & ~SupportFlag::properties) | support_flags_from_properties(properties & 0xffu);
}

void Support::set_roll_mode_absolute(std::uint32_t absolute) {
    flags = with_flag(flags & ~SupportFlag::roll_mode, SupportFlag::absolute_roll, absolute == 1);
}

void Support::set_group(std::int32_t group) {
    auto limited = group < 7 ? group : 7;
    limited = group == 0 ? 0 : limited;
    auto const shifted = static_cast<std::uint32_t>(limited) << 1;
    auto const bits = static_cast<std::uint32_t>(limited) < 4 ? shifted & 6 : shifted | 8;
    flags = (flags & ~SupportFlag::level_of_detail) | static_cast<SupportFlag>(bits);
}

Support* const* Support::find_dependency(Support* const* first, Support* const* last) const {
    auto const* const beam = query_as_beam();
    if (beam == nullptr) {
        auto const* const node = query_as_node();
        if (node == nullptr) {
            return last;
        }
        auto const* const beam_node = node->query_as_beam_node();
        if (beam_node == nullptr) {
            return last;
        }
        return std::find(first, last, beam_node->owner_beam);
    }
    auto* const* const start_match = beam->start_node->find_node_dependency(first, last);
    if (start_match != last) {
        return start_match;
    }
    return beam->end_node->find_node_dependency(first, last);
}
}
