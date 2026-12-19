#pragma once

#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"

namespace nolimits {

struct BranchTrack;
struct NLTrackTrigger;

struct AutoRemoveTempTrigger : engine::GameObject {
    AutoRemoveTempTrigger();
    ~AutoRemoveTempTrigger() override;

    engine::IntrusivePointer<BranchTrack> branch_track;
    engine::IntrusivePointer<NLTrackTrigger> trigger;
};

}
