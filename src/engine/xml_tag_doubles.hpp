#pragma once

#include "engine/xml.hpp"

#include <cstdint>

namespace engine {

bool decode_tag_doubles(XMLTagElement const* tag, std::int32_t count, double* values);

}
