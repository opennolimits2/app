#include "engine/collada/temp_export_node.hpp"

#include "engine/model.hpp"

#include <array>
#include <vector>

namespace engine::collada {
TempExportNode::TempExportNode(engine::Node* source) : node(IntrusivePointer<engine::Node>::retained(source)) {}

void TempExportNode::build_children(Model const& model) {
    for (auto const& model_node : model.nodes) {
        if (model_node->parent.get() != node.get()) {
            continue;
        }
        auto* const child = new TempExportNode(model_node.get());
        child->build_children(model);
        children.push_back(IntrusivePointer<TempExportNode>(child));
    }
}
}
