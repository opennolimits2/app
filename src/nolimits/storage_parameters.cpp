#include "nolimits/storage_parameters.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/xml.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace nolimits {
void StorageParameters::parse(engine::JobState const*, engine::XMLTagElement const& element) {
    half_x = 1.5;
    lower_y = -1;
    upper_y = 2.8;
    floor_shifts_when_spine_type = {};
    floor_shift_when_transport_a = 0;
    floor_shift_when_transport_b = 0;
    element.get_tag_double("halfx", half_x);
    element.get_tag_double("lowery", lower_y);
    element.get_tag_double("uppery", upper_y);
    element.get_tag_double("yshift_floor_when_transporta", floor_shift_when_transport_a);
    element.get_tag_double("yshift_floor_when_transportb", floor_shift_when_transport_b);
    for (std::size_t spine_type = 0; spine_type < floor_shifts_when_spine_type.size(); ++spine_type) {
        std::array<char, 0x100> tag_name;
        std::snprintf(tag_name.data(), tag_name.size(), "yshift_floor_when_spinetype%d", static_cast<std::int32_t>(spine_type));
        element.get_tag_double(tag_name.data(), floor_shifts_when_spine_type[spine_type]);
    }
}
}
