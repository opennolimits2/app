#include "nolimits/coaster_style.hpp"

#include "engine/string_tools.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/style_xml_flags.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {
namespace {
constexpr std::uint32_t SPINE_COUNT = 8;

template <typename Spine>
void read_spine_values(engine::XMLTagElement const& tag, char const* name, std::array<Spine, SPINE_COUNT>& spines, double Spine::*field) {
    auto plain = tag.tag_elements(name);
    while (auto* const element = plain.next()) {
        double value = 0;
        if (!element->get_double_text(value)) {
            continue;
        }
        if (element->attribute_count() != 0) {
            continue;
        }
        for (auto& spine : spines) {
            spine.*field = value;
        }
    }
    auto indexed = tag.tag_elements(name);
    while (auto* const element = indexed.next()) {
        if (element->attribute_count() != 1) {
            continue;
        }
        auto const* const attribute = element->attribute(0);
        if (attribute->name != "spine") {
            continue;
        }
        double value = 0;
        if (!element->get_double_text(value)) {
            continue;
        }
        auto const index = static_cast<std::uint32_t>(engine::to_int32(attribute->value.c_str()));
        if (index > SPINE_COUNT - 1) {
            continue;
        }
        spines[index].*field = value;
    }
}
}

BandMCatwalkSpine BandMCatwalkSupport::spine(std::int32_t slot) const {
    auto const index = static_cast<std::uint32_t>(std::clamp(slot, 0, static_cast<std::int32_t>(SPINE_COUNT)));
    if (index < SPINE_COUNT) {
        return spines[index];
    }
    return {.x = relative_x, .single_x = mini_catwalk_x, .y = mini_catwalk_width};
}

EurofighterCatwalkSpine EurofighterCatwalkSupport::spine(std::int32_t slot) const {
    auto const index = static_cast<std::uint32_t>(std::clamp(slot, 0, static_cast<std::int32_t>(SPINE_COUNT)));
    if (index < SPINE_COUNT) {
        return spines[index];
    }
    return {.y = flange_x, .single_x = cross_tie_arm_y};
}

void CatwalkParameters::parse_eurofighter_support(engine::XMLTagElement const& support_tag) {
    eurofighter_support = std::make_unique<EurofighterCatwalkSupport>();
    auto* const tag = support_tag.find_tag_element("eurofighter");
    if (tag == nullptr) {
        return;
    }
    auto& support = *eurofighter_support;
    tag->get_tag_double("flangex", support.flange_x);
    read_flag(*tag, "crosstie", support.cross_tie);
    tag->get_tag_double("crosstiew", support.cross_tie_width);
    read_flag(*tag, "crosstiearm", support.cross_tie_arm);
    tag->get_tag_double("crosstiearmy", support.cross_tie_arm_y);
    read_flag(*tag, "spinecolor", support.spine_color);
    read_spine_values(*tag, "y", support.spines, &EurofighterCatwalkSpine::y);
    read_spine_values(*tag, "singlex", support.spines, &EurofighterCatwalkSpine::single_x);
}

void CatwalkParameters::parse_band_m_support(engine::XMLTagElement const& support_tag) {
    band_m_support = std::make_unique<BandMCatwalkSupport>();
    auto* const tag = support_tag.find_tag_element("bandm");
    if (tag == nullptr) {
        return;
    }
    auto& support = *band_m_support;
    tag->get_tag_double("relx", support.relative_x);
    read_flag(*tag, "minicatwalk", support.mini_catwalk);
    tag->get_tag_double("minicatwalkx", support.mini_catwalk_x);
    tag->get_tag_double("minicatwalkw", support.mini_catwalk_width);
    read_spine_values(*tag, "x", support.spines, &BandMCatwalkSpine::x);
    read_spine_values(*tag, "y", support.spines, &BandMCatwalkSpine::y);
    read_spine_values(*tag, "singlex", support.spines, &BandMCatwalkSpine::single_x);
}

void CatwalkParameters::parse_box4d_support(engine::XMLTagElement const& support_tag) {
    box4d_support = std::make_unique<Box4dCatwalkSupport>();
    auto* const tag = support_tag.find_tag_element("box4d");
    if (tag == nullptr) {
        return;
    }
    auto& support = *box4d_support;
    tag->get_tag_double("x", support.x);
    tag->get_tag_double("flangex", support.flange_x);
    read_flag(*tag, "lowered", support.lowered);
    read_flag(*tag, "closed", support.closed);
    tag->get_tag_double("loweredy", support.lowered_y);
    read_flag(*tag, "crosstie", support.cross_tie);
    tag->get_tag_double("crosstiew", support.cross_tie_width);
}

void CatwalkParameters::parse(engine::JobState const*, engine::XMLTagElement const& element) {
    std::string style;
    band_m_support.reset();
    eurofighter_support.reset();
    box4d_support.reset();
    left_steel_catwalk = true;
    right_steel_catwalk = true;
    double_railing = false;
    center_floor = false;
    top_floor = false;
    bminv_center_floor = false;
    spike_vertical = false;
    step_x = 1.0;
    step_y = 0.0;
    step_width = 1.0;
    element.get_tag_double("stepx", step_x);
    element.get_tag_double("stepy", step_y);
    element.get_tag_double("stepw", step_width);
    read_flag(element, "topfloor", top_floor);
    read_flag(element, "centerfloor", center_floor);
    read_flag(element, "doublerailing", double_railing);
    read_flag(element, "bminvcenterfloor", bminv_center_floor);
    read_flag(element, "leftsteelcatwalk", left_steel_catwalk);
    read_flag(element, "rightsteelcatwalk", right_steel_catwalk);
    read_flag(element, "spikevertical", spike_vertical);
    auto* const support_tag = element.find_tag_element("support");
    if (support_tag == nullptr) {
        return;
    }
    if (!support_tag->get_attribute("style", style)) {
        return;
    }
    engine::to_lower(style);
    if (style == "eurofighter") {
        parse_eurofighter_support(*support_tag);
        return;
    }
    if (style == "box4d") {
        parse_box4d_support(*support_tag);
        return;
    }
    if (style == "bandm") {
        parse_band_m_support(*support_tag);
    }
}
}
