#pragma once

#include "engine/entity.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_footer.hpp"

#include <cstdint>
#include <map>
#include <string>

namespace nolimits {
struct ColorableSupportComponent;
struct SupportNode;
struct SupportBeam;
struct SupportRailConnector;
struct SelectableSupportComponent;

struct Support : engine::BaseObject {
    ~Support() override = default;
    virtual SelectableSupportComponent const* query_selectable_component() const = 0;
    virtual ColorableSupportComponent const* query_colorable_component() const;
    virtual SupportNode const* query_as_node() const;
    virtual SupportBeam const* query_as_beam() const;
    virtual SupportRailConnector const* query_as_rail_connector() const;

    void set_properties(std::uint32_t properties);
    void set_roll_mode_absolute(std::uint32_t absolute);
    void set_group(std::int32_t group);
    std::uint32_t main_color(CoasterStyleSettings const* style) const;

    SupportFlag flags{0x10};
    std::uint32_t group() const;
    std::uint32_t render_layers() const;
    std::uint32_t resolved_color(CoasterStyleSettings const* style, bool* unpainted_metal) const;
    SupportNode* picked_node();
    Support* const* find_dependency(Support* const* first, Support* const* last) const;
    void describe_pick_object(std::string& selection_text, std::string& detail_text);
};
}
