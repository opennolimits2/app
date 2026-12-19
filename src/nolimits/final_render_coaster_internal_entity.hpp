#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/track.hpp"

namespace nolimits {
struct CoasterIntern;

struct FinalRenderCoasterInternalEntity : engine::Entity {
    ~FinalRenderCoasterInternalEntity() override;

    engine::IntrusivePointer<FinalRenderCoasterInternalEntity> next_linked_list;
    CoasterIntern* owner_intern = nullptr;
};
}
