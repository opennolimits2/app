#include "nolimits/wood_magic.hpp"

#include <algorithm>
#include <vector>

namespace nolimits {

WoodMagicTube& append_wood_default_tube(std::vector<WoodMagicTube>& tubes) {
    auto& tube = tubes.emplace_back();
    tube.node1_index = -1;
    tube.node2_index = -1;
    tube.node1_type = WoodMagicNodeType::free_node;
    tube.node2_type = WoodMagicNodeType::free_node;
    tube.used_beam_nodes = 0;
    return tube;
}

}
