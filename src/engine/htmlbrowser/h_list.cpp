#include "engine/htmlbrowser/h_list.hpp"

#include "engine/htmlbrowser/h_rounding.hpp"

#include <cstdint>

namespace engine::htmlbrowser {

HList::~HList() = default;

std::int32_t HList::natural_width() {
    if (children.size() == 0) {
        return 0;
    }
    return HBlock::natural_width() + scaled(INDENT_SCALE);
}

}
