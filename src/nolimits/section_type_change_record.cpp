#include "nolimits/section_type_change_record.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/track_segmentation.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
NLSection* SectionTypeChangeRecord::section_in(NLCoaster const& coaster) const {
    auto const& sections = coaster.checked_track(static_cast<std::uint64_t>(static_cast<std::int64_t>(track_index))).segmentation()->sections;
    return sections[static_cast<std::size_t>(static_cast<std::int64_t>(section_index))];
}
}
