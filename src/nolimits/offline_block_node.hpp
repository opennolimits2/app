#pragma once

#include "nolimits/block_node_with_section.hpp"
#include "nolimits/block_system.hpp"

namespace nolimits {
struct OfflineBlockNode : BlockNodeWithSection {
    using BlockNodeWithSection::BlockNodeWithSection;
    void activate(BlockMode new_mode) override;
    void update(float time_step) override;
    void set_mode(BlockMode new_mode) override;
};
}
