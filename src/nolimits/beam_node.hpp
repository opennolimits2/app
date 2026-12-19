#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/vector.hpp"
#include "nolimits/support_handle_type.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct SupportHandle;

struct BeamNode {
    SupportHandleType type = SupportHandleType::none;
    std::array<std::uint32_t, 3> parameters;

    static BeamNode read(engine::File* file);
    static BeamNode from_handle(SupportHandle const& handle);
    void write(engine::File* file) const;
};
}
