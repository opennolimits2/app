#include "engine/scene_node_identifiers.hpp"

#include "engine/node.hpp"

#include <cstdint>

namespace engine {
std::uint32_t SceneNodeIdentifiers::find_parent_identifier(Node const* node) const {
    if (node->parent == nullptr) {
        return 0;
    }
    return find_identifier(node->parent.get());
}

void SceneNodeIdentifiers::assign_identifier(Node* node, std::uint32_t identifier) {
    for (auto entry = node_by_identifier.begin(); entry != node_by_identifier.end(); ++entry) {
        if (entry->second.get() == node) {
            node_by_identifier.erase(entry);
            break;
        }
    }
    if (identifier == 0) {
        return;
    }
    auto& slot = node_by_identifier[identifier];
    if (slot.get() == node) {
        return;
    }
    slot = IntrusivePointer<Node>::retained(node);
}

void SceneNodeIdentifiers::assign_parent_identifier(Node* node, std::uint32_t parent_identifier) {
    parent_identifier_by_node.try_emplace(IntrusivePointer<Node>::retained(node)).first->second = parent_identifier;
}

IntrusivePointer<Node> SceneNodeIdentifiers::find_parent(Node* node) {
    IntrusivePointer<Node> result;
    auto const entry = parent_identifier_by_node.find(IntrusivePointer<Node>::retained(node));
    if (entry == parent_identifier_by_node.end()) {
        return result;
    }
    auto const parent_identifier = entry->second;
    if (parent_identifier == 0) {
        return result;
    }
    auto const parent = node_by_identifier.find(parent_identifier);
    if (parent == node_by_identifier.end()) {
        return result;
    }
    if (parent->second == nullptr) {
        return result;
    }
    result = parent->second;
    return result;
}

std::uint32_t SceneNodeIdentifiers::find_identifier(Node const* node) const {
    for (auto const& entry : node_by_identifier) {
        if (entry.second.get() == node) {
            return entry.first;
        }
    }
    return 0;
}
}
