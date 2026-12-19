#include "engine/collada/interpreter.hpp"

#include <memory>
#include <string>
#include <utility>

namespace engine::collada {
PooledString::PooledString(ColladaLoader* owner) : loader(owner), node(std::move(owner->name_chain)) {
    if (node == nullptr) {
        node = std::make_unique<ColladaNameNode>();
        return;
    }
    loader->name_chain = std::move(node->next);
    node->name.clear();
}

PooledString::~PooledString() {
    node->next = std::move(loader->name_chain);
    loader->name_chain = std::move(node);
}

std::string& PooledString::value() {
    return node->name;
}

}
