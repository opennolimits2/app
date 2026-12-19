#pragma once

#include "engine/flags.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix3x3.hpp"
#include "engine/node_owner.hpp"
#include "engine/quaternion.hpp"
#include "engine/ref_object.hpp"
#include "engine/rotation_key.hpp"
#include "engine/rotation_key_cache.hpp"
#include "engine/vector.hpp"
#include "engine/vector_key_cache.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct VectorKeyFrame {
    double time = 0;
    Vector3<float> value;
    float tension = 0;
    float continuity = 0;
    float bias = 0;
};

struct RotationKeyFrame {
    double time = 0;
    RotationKey key;
    float tension = 0;
    float continuity = 0;
    float bias = 0;
};

struct RefObject;
struct NodeCache;
struct Light;
struct MeshBase;

using NodeOwnerReference = std::unique_ptr<NodeOwner>;

NodeOwnerReference create_node_owner();
std::unique_ptr<Matrix4x3rm<float>> create_camera_transform();

enum class NodeFlag : std::uint16_t {
    rotation_keys_invalid = 0x1,
    scale_keys_invalid = 0x2,
    translation_keys_invalid = 0x4,
    hermite_translation = 0x10,
    squad_rotation = 0x20,
    hermite_scale = 0x40,
    axis_rotation = 0x80,
    without_pivot = 0x100,
    skinned = 0x200,
};

}

template <>
inline constexpr bool is_flag_enum<engine::NodeFlag> = true;

namespace engine {

struct Node : RefObject {
    Node();
    ~Node() override;

    NodeFlag flags = NodeFlag::without_pivot;
    Vector3<float> pivot;
    IntrusivePointer<Node> parent;
    std::string name;
    std::vector<VectorKeyFrame> translation_keys;
    std::vector<RotationKeyFrame> rotation_keys;
    std::vector<VectorKeyFrame> scale_keys;
    std::vector<VectorKeyCache> translation_cache;
    std::vector<RotationKeyCache> rotation_cache;
    std::vector<VectorKeyCache> scale_cache;
    std::unique_ptr<Matrix4x3rm<float>> camera_transform;
    std::unique_ptr<Light> light;
    NodeOwnerReference owner;

    void build_key_caches();
    bool time_range(double* minimum, double* maximum) const;
    void set_pivot(Vector3<float> const& value);
    void set_name(std::string const& value);
    void set_name_text(char const* value);
    void set_parent(Node* new_parent);
    void set_owner(NodeOwnerReference& replacement);
    void set_light(std::unique_ptr<Light>& replacement);
    void assign_parent(Node* new_parent);
    void clear_key_frames();
    void resize_translation_keys(std::int32_t count, bool option);
    void resize_rotation_keys(std::int32_t count, bool squad);
    void resize_scale_keys(std::int32_t count, bool hermite);
    void assign(Node const& source);
    void set_camera_transform(std::unique_ptr<Matrix4x3rm<float>>& source);

private:
    template <typename Key>
    static void verify_key_order(std::vector<Key> const& keys);
    template <typename Key>
    static void merge_key_times(std::vector<Key> const& keys, bool valid, double* minimum, double* maximum);
    static float span_factor(double doubled_duration, double span, float tension);
    static void build_vector_key_cache(std::vector<VectorKeyFrame> const& keys, std::vector<VectorKeyCache>& cache, bool hermite);
    static void build_squad_controls(std::vector<RotationKeyFrame> const& keys, std::vector<RotationKeyCache>& cache, std::size_t count);
};

}
