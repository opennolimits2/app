#pragma once

#include "nolimits/supports.hpp"

namespace nolimits {
struct SupportNode;
struct SupportNodeIterator;

struct SupportClearAttachedBeamsCacheNodeIterator : SupportNodeIterator {
    void visit(SupportNode* node) const override;
};
}
