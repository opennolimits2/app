#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/strip_node.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace engine {
struct TriangleStrip;

using StripNodePointer = std::unique_ptr<StripNode>;
}
