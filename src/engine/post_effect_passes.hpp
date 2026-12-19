#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine {

struct DynamicDraw;
struct RendererContext;
struct Texture;

void binomial_row(std::int32_t count, std::int32_t* row, std::int32_t* scratch);

}
