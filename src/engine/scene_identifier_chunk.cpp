#include "engine/scene_identifier_chunk.hpp"

#include "engine/node.hpp"
#include "engine/scene_node_identifiers.hpp"

namespace engine {
SceneIdentifierChunk::SceneIdentifierChunk(Node* new_node, SceneNodeIdentifiers* new_identifiers) {
    node = IntrusivePointer<Node>::retained(new_node);
    identifiers = new_identifiers;
}

SceneIdentifierChunk::~SceneIdentifierChunk() = default;

void SceneIdentifierChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, identifiers->find_identifier(node.get()));
}

void SceneIdentifierChunk::read(File* file) {
    auto const identifier = ChunkedFile::read_uint32(file);
    identifiers->assign_identifier(node.get(), identifier);
}
}
