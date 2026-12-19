#include "nolimits/coaster_edit_handles.hpp"

#include "engine/allege.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"

#include <cstddef>
#include <vector>

namespace nolimits {

namespace {

template <typename Element>
Element checked_element(std::vector<Element> const& elements, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, elements.size());
    return elements[index];
}
}

}
