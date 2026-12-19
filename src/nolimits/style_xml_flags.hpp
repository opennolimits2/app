#pragma once

#include "engine/xml.hpp"

namespace nolimits {

inline void read_flag(engine::XMLTagElement const& tag, char const* name, bool& flag) {
    tag.get_tag_bool(name, flag);
}

}
