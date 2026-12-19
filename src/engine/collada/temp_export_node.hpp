#pragma once

#include "engine/collada/collada_export.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/node.hpp"
#include "engine/ref_object.hpp"

#include <map>
#include <vector>

namespace engine::collada {
struct TempExportNode : RefObject {
    explicit TempExportNode(engine::Node* source);

    void build_children(Model const& model);

    IntrusivePointer<engine::Node> node;
    std::vector<IntrusivePointer<TempExportNode>> children;
};
}
