#pragma once

#include <cstdint>
#include <vector>

namespace engine {
struct OwnedEntityExtraDataSlot {
    std::int32_t index = -1;

    OwnedEntityExtraDataSlot() = default;
    OwnedEntityExtraDataSlot(OwnedEntityExtraDataSlot const&) = delete;
    OwnedEntityExtraDataSlot& operator=(OwnedEntityExtraDataSlot const&) = delete;
    ~OwnedEntityExtraDataSlot();
    void allocate();
    void reset();
};
}
