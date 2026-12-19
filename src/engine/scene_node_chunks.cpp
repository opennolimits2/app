#include "engine/scene_identifier_chunk.hpp"

#include "engine/allege.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_model_chunks.hpp"
#include "engine/scene_node_identifiers.hpp"
#include "engine/scene_nodes_chunk.hpp"
#include "engine/scene_timing_chunk.hpp"
#include "engine/scene_visibility_chunk.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
namespace {
enum class SceneNodeSubChunk : std::uint32_t {
    identifier = 0,
    rotation_keys = 1,
    translation_keys = 2,
    scale_keys = 3,
    visibility = 4,
};

constexpr std::uint32_t HELPER_IDENTIFIER = 0x48454c50;
constexpr std::uint32_t MESH_NODE_IDENTIFIER = 0x4d534e44;
constexpr std::uint32_t CAMERA_NODE_IDENTIFIER = 0x43414d4e;
constexpr std::uint32_t LIGHT_NODE_IDENTIFIER = 0x4c47484e;
constexpr std::uint32_t NODE_IDENTIFIERS_IDENTIFIER = 0x4e4f4944;
constexpr std::uint32_t ROTATION_IDENTIFIER = 0x524f5454;
constexpr std::uint32_t TRANSLATION_IDENTIFIER = 0x504f5354;
constexpr std::uint32_t SCALE_IDENTIFIER = 0x53434c54;
constexpr std::uint32_t VISIBILITY_IDENTIFIER = 0x56495354;
constexpr std::uint32_t TIMING_IDENTIFIER = 0x54434254;
constexpr std::uint32_t CAMERA_PADDING = 0x40;

}

template <SceneKeyKind kind>
std::int32_t SceneKeyChunk<kind>::rounded_milliseconds(double seconds) {
    auto const scaled = seconds * 1000.0;
    auto const maximum = propagating_maximum(scaled, 0.0);
    auto const adjustment = !(maximum >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5;
    return static_cast<std::int32_t>(maximum + adjustment);
}

std::uint32_t SceneIdentifierChunk::identifier() const {
    return NODE_IDENTIFIERS_IDENTIFIER;
}

ChunkedFileChunk* SceneNodesChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner* owner) const {
    ASSERT(helper_nodes.size() < UINT32_MAX);

    ASSERT(mesh_nodes.size() < UINT32_MAX);

    ASSERT(camera_nodes.size() < UINT32_MAX);

    ASSERT(light_nodes.size() < UINT32_MAX);

    auto const helper_count = static_cast<std::uint32_t>(helper_nodes.size());
    auto const mesh_count = static_cast<std::uint32_t>(mesh_nodes.size());
    auto const camera_count = static_cast<std::uint32_t>(camera_nodes.size());
    auto const light_count = static_cast<std::uint32_t>(light_nodes.size());
    auto const mesh_end = helper_count + mesh_count;
    auto const camera_end = mesh_end + camera_count;
    auto const light_end = camera_end + light_count;
    auto* const shared_identifiers = const_cast<SceneNodeIdentifiers*>(&identifiers);
    if (helper_count > index) {
        *owner = std::make_unique<SceneNodeChunk<SceneNodeKind::helper>>(model.get(), helper_nodes[index].get(), shared_identifiers);
    } else if (index - helper_count < mesh_count) {
        *owner = std::make_unique<SceneNodeChunk<SceneNodeKind::mesh>>(model.get(), mesh_nodes[index - helper_count].get(), shared_identifiers);
    } else if (index >= mesh_end && index < camera_end) {
        *owner = std::make_unique<SceneNodeChunk<SceneNodeKind::camera>>(model.get(), camera_nodes[index - mesh_end].get(), shared_identifiers);
    } else if (index >= camera_end && index < light_end) {
        *owner = std::make_unique<SceneNodeChunk<SceneNodeKind::light>>(model.get(), light_nodes[index - camera_end].get(), shared_identifiers);
    }
    return owner->get();
}

ChunkedFileChunk* SceneNodesChunk::create_sub_chunk(File*, std::uint32_t identifier, std::uint32_t, ChunkedFileChunkOwner* owner) {
    std::vector<Node*> cameras;
    std::vector<Node*> lights;
    if (identifier == CAMERA_NODE_IDENTIFIER || identifier == LIGHT_NODE_IDENTIFIER) {
        auto const count = static_cast<std::int32_t>(model->node_count());
        for (std::int32_t position = 0; position < count; ++position) {
            auto* const node = model->node_at(position);
            if (node->camera_transform != nullptr) {
                cameras.push_back(node);
            } else if (node->light != nullptr) {
                lights.push_back(node);
            }
        }
    }
    if (identifier == CAMERA_NODE_IDENTIFIER) {
        if (camera_cursor >= cameras.size()) {
            return owner->get();
        }
        *owner = std::make_unique<SceneNodeChunk<SceneNodeKind::camera>>(model.get(), cameras[camera_cursor], &identifiers);
        ++camera_cursor;
        return owner->get();
    }
    if (identifier == LIGHT_NODE_IDENTIFIER) {
        if (light_cursor >= lights.size()) {
            return owner->get();
        }
        *owner = std::make_unique<SceneNodeChunk<SceneNodeKind::light>>(model.get(), lights[light_cursor], &identifiers);
        ++light_cursor;
        return owner->get();
    }
    if (identifier == HELPER_IDENTIFIER) {
        auto node = create_node();
        model->add_node(node.get());
        *owner = std::make_unique<SceneNodeChunk<SceneNodeKind::helper>>(model.get(), node.get(), &identifiers);
        return owner->get();
    }
    if (identifier == MESH_NODE_IDENTIFIER) {
        auto node = create_node();
        {
            auto node_owner = create_node_owner();
            node->set_owner(node_owner);
        }
        model->add_node(node.get());
        *owner = std::make_unique<SceneNodeChunk<SceneNodeKind::mesh>>(model.get(), node.get(), &identifiers);
        return owner->get();
    }
    return owner->get();
}

template <SceneNodeKind kind>
SceneNodeChunk<kind>::SceneNodeChunk(Model* new_model, Node* new_node, SceneNodeIdentifiers* new_identifiers) {
    model = IntrusivePointer<Model>::retained(new_model);
    node = IntrusivePointer<Node>::retained(new_node);
    identifiers = new_identifiers;
}

template <SceneNodeKind kind>
SceneNodeChunk<kind>::~SceneNodeChunk() = default;

template <SceneNodeKind kind>
std::uint32_t SceneNodeChunk<kind>::identifier() const {
    if constexpr (kind == SceneNodeKind::camera) {
        return CAMERA_NODE_IDENTIFIER;
    } else if constexpr (kind == SceneNodeKind::light) {
        return LIGHT_NODE_IDENTIFIER;
    } else if constexpr (kind == SceneNodeKind::mesh) {
        return MESH_NODE_IDENTIFIER;
    } else {
        return HELPER_IDENTIFIER;
    }
}

template <SceneNodeKind kind>
void SceneNodeChunk<kind>::write(File* file) const {
    if constexpr (kind == SceneNodeKind::camera || kind == SceneNodeKind::light) {
        ChunkedFile::write_uint32(file, identifiers->find_parent_identifier(node.get()));
        ChunkedFile::write_padding(file, CAMERA_PADDING);
    } else if constexpr (kind == SceneNodeKind::mesh) {
        ChunkedFile::write_text(file, node->name.c_str());
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(model->mesh_index(node->owner->mesh.get()) + 1));
        ChunkedFile::write_uint32(file, identifiers->find_parent_identifier(node.get()));
        ChunkedFile::write_vector3(file, node->pivot);
    } else {
        ChunkedFile::write_uint32(file, identifiers->find_identifier(node.get()));
        ChunkedFile::write_text(file, node->name.c_str());
        ChunkedFile::write_uint32(file, identifiers->find_parent_identifier(node.get()));
        ChunkedFile::write_vector3(file, node->pivot);
    }
}

template <SceneNodeKind kind>
void SceneNodeChunk<kind>::read(File* file) {
    if constexpr (kind == SceneNodeKind::camera || kind == SceneNodeKind::light) {
        auto const parent_identifier = ChunkedFile::read_uint32(file);
        identifiers->assign_parent_identifier(node.get(), parent_identifier);
        ChunkedFile::skip(file, CAMERA_PADDING);
    } else if constexpr (kind == SceneNodeKind::mesh) {
        ChunkedFile::read_string(file, &node->name);
        auto const mesh_number = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
        MeshBase* mesh = nullptr;
        if (mesh_number - 1 >= 0 && !(static_cast<std::int32_t>(model->mesh_count()) < mesh_number)) {
            mesh = model->mesh_at(mesh_number - 1);
        }
        node->owner->set_mesh(mesh);
        auto const parent_identifier = ChunkedFile::read_uint32(file);
        identifiers->assign_parent_identifier(node.get(), parent_identifier);
        auto const pivot = ChunkedFile::read_vector3(file);
        node->set_pivot(pivot);
    } else {
        auto const identifier = ChunkedFile::read_uint32(file);
        identifiers->assign_identifier(node.get(), identifier);
        ChunkedFile::read_string(file, &node->name);
        auto const parent_identifier = ChunkedFile::read_uint32(file);
        identifiers->assign_parent_identifier(node.get(), parent_identifier);
        auto const pivot = ChunkedFile::read_vector3(file);
        node->set_pivot(pivot);
    }
}

template <SceneNodeKind kind>
ChunkedFileChunk* SceneNodeChunk<kind>::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner* owner) const {
    switch (static_cast<SceneNodeSubChunk>(index)) {
    case SceneNodeSubChunk::identifier:
        *owner = std::make_unique<SceneIdentifierChunk>(node.get(), identifiers);
        break;
    case SceneNodeSubChunk::rotation_keys:
        *owner = std::make_unique<SceneKeyChunk<SceneKeyKind::rotation>>(node.get());
        break;
    case SceneNodeSubChunk::translation_keys:
        *owner = std::make_unique<SceneKeyChunk<SceneKeyKind::translation>>(node.get());
        break;
    case SceneNodeSubChunk::scale_keys:
        *owner = std::make_unique<SceneKeyChunk<SceneKeyKind::scale>>(node.get());
        break;
    case SceneNodeSubChunk::visibility:
        *owner = std::make_unique<SceneVisibilityChunk>(node.get());
        break;
    default:
        break;
    }
    return owner->get();
}

template <SceneNodeKind kind>
ChunkedFileChunk* SceneNodeChunk<kind>::create_sub_chunk(File*, std::uint32_t identifier, std::uint32_t, ChunkedFileChunkOwner* owner) {
    if (identifier == NODE_IDENTIFIERS_IDENTIFIER) {
        *owner = std::make_unique<SceneIdentifierChunk>(node.get(), identifiers);
    } else if (identifier == TRANSLATION_IDENTIFIER) {
        *owner = std::make_unique<SceneKeyChunk<SceneKeyKind::translation>>(node.get());
    } else if (identifier == ROTATION_IDENTIFIER) {
        *owner = std::make_unique<SceneKeyChunk<SceneKeyKind::rotation>>(node.get());
    } else if (identifier == SCALE_IDENTIFIER) {
        *owner = std::make_unique<SceneKeyChunk<SceneKeyKind::scale>>(node.get());
    } else if (identifier == VISIBILITY_IDENTIFIER) {
        *owner = std::make_unique<SceneVisibilityChunk>(node.get());
    }
    return owner->get();
}

template struct SceneNodeChunk<SceneNodeKind::camera>;
template struct SceneNodeChunk<SceneNodeKind::light>;
template struct SceneNodeChunk<SceneNodeKind::mesh>;
template struct SceneNodeChunk<SceneNodeKind::helper>;

std::uint32_t SceneTimingChunk::identifier() const {
    return TIMING_IDENTIFIER;
}

template <SceneKeyKind kind>
SceneKeyChunk<kind>::SceneKeyChunk(Node* new_node) {
    node = IntrusivePointer<Node>::retained(new_node);
}

template <SceneKeyKind kind>
SceneKeyChunk<kind>::~SceneKeyChunk() = default;

template <SceneKeyKind kind>
std::uint32_t SceneKeyChunk<kind>::identifier() const {
    if constexpr (kind == SceneKeyKind::translation) {
        return TRANSLATION_IDENTIFIER;
    } else if constexpr (kind == SceneKeyKind::rotation) {
        return ROTATION_IDENTIFIER;
    } else {
        return SCALE_IDENTIFIER;
    }
}

template <SceneKeyKind kind>
void SceneKeyChunk<kind>::write(File* file) const {
    if constexpr (kind == SceneKeyKind::translation) {
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(has_flag(node->flags, NodeFlag::hermite_translation)));
        auto const count = node->translation_keys.size();
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(count));
        if (static_cast<std::int32_t>(count) < 1) {
            return;
        }
        for (std::uint64_t position = 0; position != static_cast<std::uint32_t>(count); ++position) {
            auto const& key = node->translation_keys[position];
            ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(rounded_milliseconds(key.time)));
            ChunkedFile::write_uint32(file, 0);
            ChunkedFile::write_vector3(file, key.value);
        }
    } else if constexpr (kind == SceneKeyKind::rotation) {
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(has_flag(node->flags, NodeFlag::squad_rotation)));
        auto const count = node->rotation_keys.size();
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(count));
        if (static_cast<std::int32_t>(count) < 1) {
            return;
        }
        for (std::uint64_t position = 0; position != static_cast<std::uint32_t>(count); ++position) {
            auto const& key = node->rotation_keys[position];
            ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(rounded_milliseconds(key.time)));
            ChunkedFile::write_uint32(file, 0);
            ChunkedFile::write_float(file, key.key.angle);
            ChunkedFile::write_vector3(file, key.key.axis);
        }
    } else {
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(has_flag(node->flags, NodeFlag::hermite_scale)));
        auto const count = node->scale_keys.size();
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(count));
        if (static_cast<std::int32_t>(count) < 1) {
            return;
        }
        for (std::uint64_t position = 0; position != static_cast<std::uint32_t>(count); ++position) {
            auto const& key = node->scale_keys[position];
            ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(rounded_milliseconds(key.time)));
            ChunkedFile::write_uint32(file, 0);
            ChunkedFile::write_vector3(file, key.value);
        }
    }
}

template <SceneKeyKind kind>
void SceneKeyChunk<kind>::read(File* file) {
    auto const option = (ChunkedFile::read_uint32(file) & 1) != 0;
    auto const count = ChunkedFile::read_uint32(file);
    constexpr double MILLISECONDS = 1000.0;
    if constexpr (kind == SceneKeyKind::translation) {
        node->resize_translation_keys(static_cast<std::int32_t>(count), option);
        if (static_cast<std::int32_t>(count) >= 1) {
            for (std::uint64_t position = 0; position != static_cast<std::uint32_t>(count); ++position) {
                node->flags |= NodeFlag::translation_keys_invalid;
                auto& key = node->translation_keys[position];
                key.time = static_cast<double>(static_cast<std::int32_t>(ChunkedFile::read_uint32(file))) / MILLISECONDS;
                ChunkedFile::read_uint32(file);
                key.value = ChunkedFile::read_vector3(file);
            }
        }
    } else if constexpr (kind == SceneKeyKind::rotation) {
        node->resize_rotation_keys(static_cast<std::int32_t>(count), option);
        if (static_cast<std::int32_t>(count) >= 1) {
            for (std::uint64_t position = 0; position != static_cast<std::uint32_t>(count); ++position) {
                node->flags |= NodeFlag::rotation_keys_invalid;
                auto& key = node->rotation_keys[position];
                key.time = static_cast<double>(static_cast<std::int32_t>(ChunkedFile::read_uint32(file))) / MILLISECONDS;
                ChunkedFile::read_uint32(file);
                auto const angle = ChunkedFile::read_float(file);
                auto const axis = ChunkedFile::read_vector3(file);
                key.key.set(angle, axis);
            }
        }
    } else {
        node->resize_scale_keys(static_cast<std::int32_t>(count), option);
        if (static_cast<std::int32_t>(count) >= 1) {
            for (std::uint64_t position = 0; position != static_cast<std::uint32_t>(count); ++position) {
                node->flags |= NodeFlag::scale_keys_invalid;
                auto& key = node->scale_keys[position];
                key.time = static_cast<double>(static_cast<std::int32_t>(ChunkedFile::read_uint32(file))) / MILLISECONDS;
                ChunkedFile::read_uint32(file);
                key.value = ChunkedFile::read_vector3(file);
            }
        }
    }
    node->build_key_caches();
}

template <SceneKeyKind kind>
ChunkedFileChunk* SceneKeyChunk<kind>::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner* owner) const {
    if (index != 0) {
        return owner->get();
    }
    if (!has_flag(node->flags, kind == SceneKeyKind::translation ? NodeFlag::hermite_translation
                               : kind == SceneKeyKind::rotation  ? NodeFlag::squad_rotation
                                                                  : NodeFlag::hermite_scale)) {
        return owner->get();
    }
    *owner = std::make_unique<SceneTimingChunk>(node.get(), kind);
    return owner->get();
}

template <SceneKeyKind kind>
ChunkedFileChunk* SceneKeyChunk<kind>::create_sub_chunk(File*, std::uint32_t identifier, std::uint32_t, ChunkedFileChunkOwner* owner) {
    if (identifier != TIMING_IDENTIFIER) {
        return owner->get();
    }
    *owner = std::make_unique<SceneTimingChunk>(node.get(), kind);
    return owner->get();
}

template struct SceneKeyChunk<SceneKeyKind::translation>;
template struct SceneKeyChunk<SceneKeyKind::rotation>;
template struct SceneKeyChunk<SceneKeyKind::scale>;

std::uint32_t SceneVisibilityChunk::identifier() const {
    return VISIBILITY_IDENTIFIER;
}

}
