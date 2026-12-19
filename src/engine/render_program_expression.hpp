#pragma once

#include "engine/render_target_attachment_bit.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::renderprogramparser {

struct InternObject {
    virtual ~InternObject() = default;
};

}
