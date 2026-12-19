#pragma once

#include "engine/allege.hpp"
#include "engine/xml.hpp"
#include "nolimits/support_flags.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {

struct SupportBeam;
struct SupportFooterNode;
struct SupportFreeNode;
struct SupportRailConnector;

using SupportXmlIdentifiers = std::map<void const*, std::string>;

template <typename Element>
Element* checked_support_element(std::vector<Element*> const& vector, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, vector.size());
    return vector[index];
}

template <typename Element>
Element* checked_support_element(std::vector<std::unique_ptr<Element>> const& vector, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, vector.size());
    return vector[index].get();
}

void write_support_flags(engine::XMLTagElement* tag, SupportFlag const* flags, std::uint32_t color);
void read_support_flags(engine::XMLTagElement const* tag, SupportFlag* flags, std::uint32_t* color);
void export_support_rail_connector(SupportXmlIdentifiers& identifiers, engine::XMLTagElement* parent, SupportRailConnector* connector,
                                   double center_rails_coord, std::int32_t custom_track_index);
void export_support_beam(SupportXmlIdentifiers& identifiers, engine::XMLTagElement* parent, SupportBeam* beam);

}
