#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct SceneNodeIdentifiers {
    std::map<std::uint32_t, IntrusivePointer<Node>> node_by_identifier;
    std::map<IntrusivePointer<Node>, std::uint32_t, AddressOrder<Node>> parent_identifier_by_node;

    SceneNodeIdentifiers() = default;
    SceneNodeIdentifiers(SceneNodeIdentifiers const&) = delete;
    SceneNodeIdentifiers& operator=(SceneNodeIdentifiers const&) = delete;

    void assign_identifier(Node* node, std::uint32_t identifier);
    void assign_parent_identifier(Node* node, std::uint32_t parent_identifier);
    IntrusivePointer<Node> find_parent(Node* node);
    std::uint32_t find_identifier(Node const* node) const;
    std::uint32_t find_parent_identifier(Node const* node) const;
};
}
