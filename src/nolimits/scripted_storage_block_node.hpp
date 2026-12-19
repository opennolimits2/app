#pragma once

#include "nolimits/scripted_block_node.hpp"
#include "nolimits/scripted_block_node_with_section.hpp"

namespace nolimits {
struct ScriptedStorageBlockNode : ScriptedBlockNodeWithSection {
    using ScriptedBlockNodeWithSection::ScriptedBlockNodeWithSection;
};
}
