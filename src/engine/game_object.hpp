#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/dynamic_bit_set.hpp"
#include "engine/entity.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/flags.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/spin_lock.hpp"
#include "engine/visible_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct EntityMessageDelegateInterface;
struct Texture;

struct GameObjectCustomParameters {
    std::array<std::uint8_t, 16> defined = {};
    std::array<Vector4<float>, 16> values;
    float rotation_angle = 0;
    std::uint32_t animation_frame = 0;
};

struct GameObjectSlot {
    std::uint32_t key = 0;
    std::array<std::uint32_t, 4> integers = {};
    std::array<float, 4> floats = {};
    IntrusivePointer<EntityParameters> value;
};

struct CollisionBox;
struct DynamicDraw;
struct MeshBase;
struct Ray;
struct RayIntersection;
struct GameObject;
enum class SceneQueryMode : std::int32_t;
struct DynamicDraw;
struct FrustumQuery;
struct Octree;
struct OctreeNode;
struct RefObject;
struct AlignedSweep;
struct SceneQuery;
struct SoftwareOcclusionState;
struct ViewState;

struct LevelOfDetailFadeEntry {
    std::uint32_t frame = 0;
    float fade = 0;
    std::int8_t current_level = 0;
    std::uint8_t target_level = 0;
    std::uint16_t key = 0;
};

struct GameObjectExtraDataStates {
    std::vector<LevelOfDetailFadeEntry> entries;
};

struct LevelOfDetailFadeRequest {
    std::uint32_t frame = 0;
    std::uint8_t level = 0;
    bool reverse_fade_only = false;
    std::uint32_t entry_frame = 0;
    float fade = 0;
    std::int8_t current_level = 0;
    std::uint8_t target_level = 0;
    std::uint16_t key = 0;
};

enum class GameObjectFlag : std::uint32_t {
    child_object = 0x1,
    octree_octant = 0x1e,
    renderable = 0x20,
    world_changed = 0x40,
    local_bounds_dirty = 0x80,
    identity_world = 0x100,
    has_parts = 0x200,
    moving_object = 0x400,
    axis_aligned_bounds = 0x800,
    visible_children = 0x1000,
    unaffected_by_lights = 0x2000,
    uniform_scale = 0x4000,
    receives_light_state_bits = 0x8000,
    uses_blend = 0x10000,
    deferred_update = 0x20000,
    ignored_by_wind_scaling = 0x40000,
    secondary_octree = 0x80000,
    excluded_from_octree = 0x100000,
    parent_message = 0x200000,
    fades_levels_of_detail = 0x400000,
    fades_last_level_of_detail = 0x800000,
    hidden = 0x1000000,
};

}

template <>
inline constexpr bool is_flag_enum<engine::GameObjectFlag> = true;

namespace engine {

enum class DebugDrawFlag : std::uint8_t {
    octree_node_bounds = 0x1,
    object_bounds = 0x2,
    light_bounds = 0x4,
};

}

template <>
inline constexpr bool is_flag_enum<engine::DebugDrawFlag> = true;

namespace engine {

constexpr auto bounds_state_flags = GameObjectFlag::renderable | GameObjectFlag::world_changed | GameObjectFlag::local_bounds_dirty;

struct GameObjectFlags {
    GameObjectFlag bits{};

    GameObjectFlags() = default;

    explicit GameObjectFlags(GameObjectFlag value) : bits(value) {}

    GameObjectFlags(GameObjectFlags const& other) : bits(other.bits) {}

    GameObjectFlags& operator=(GameObjectFlags const& other) = default;
};

struct OctreeIterator;
struct ObjectAngleStates;
struct ObjectAngleState;
struct ObjectAngleSettings;
struct IntersectionObject;

struct GameObject : Entity {
    explicit GameObject(GameObjectFlag const& initial_flags);
    ~GameObject() override;
    void const* query_interface(void const* identifier) const override;
    bool handle_message(void* message) override;
    bool advance_level_of_detail_fade(float seconds) override;
    virtual void on_inserted_into_octree(Octree* octree);
    virtual void on_removed_from_octree(Octree* octree);
    virtual void shrink_to_fit();
    virtual bool draw_debug_bounds(ViewState const* view, std::int32_t plane_mask, DebugDrawFlag const* mode, DynamicDraw* draw);
    virtual void draw_bounding_box(DynamicDraw* draw, DebugDrawFlag const* mode);
    virtual std::int32_t select_level_of_detail(ViewState const& view) const;
    virtual void render(ViewState const* view, std::int32_t level_of_detail);
    virtual bool intersect_ray(RayIntersection* intersection, Ray const* ray);
    virtual bool intersects_ray(std::uint32_t layer_mask, SceneQueryMode const* trace_flags, Ray const* ray);
    virtual bool intersects_box(OrientedBoundingBox const* box);
    virtual bool query_frustum(FrustumQuery* query);
    virtual void compute_local_bounding_box(OrientedBoundingBox* result) const;
    virtual bool trace_collision(MeshBase* collision, Vector3<float> const* origin, Vector3<float> const* direction, SceneQueryMode const* trace_flags,
                                 float* maximum_distance, Vector3<float>* hit_position, Plane<float>* hit_plane, std::int32_t* hit_index);

    IntrusivePointer<GameObject> next_in_octree_node;
    IntrusivePointer<GameObject> first_child;
    IntrusivePointer<GameObject> next_sibling;
    OrientedBoundingBox bounding_box = {};
    std::uint32_t requested_render_layers = 0;
    std::uint32_t render_layers = 0;
    GameObjectFlag flags{};
    std::int32_t world_frame = 0;
    OrientedBoundingBox local_bounding_box;
    float sky_light_factor = 0;
    IntrusivePointer<MeshBase> collision_geometry;
    GameObject* previous_in_octree_node = nullptr;
    OctreeNode* octree_node = nullptr;
    GameObject const* parent_object = nullptr;
    DynamicBitSet engine_state_bits;
    Matrix4x3rm<float> world;
    Matrix4x3rm<float> previous_world;
    mutable Matrix4x3rm<float> inverse_world;
    std::shared_ptr<Texture const> object_texture;
    std::unique_ptr<GameObjectCustomParameters> custom_parameters;
    std::vector<GameObjectSlot> slot_storage;
    EntityMessageDelegateInterface* entity_message_delegate = nullptr;
    std::unique_ptr<GameObjectExtraDataStates> extra_data_states;
    mutable std::unique_ptr<ObjectAngleStates> angle_states;
    mutable std::atomic<bool> inverse_world_valid = false;
    mutable bool level_of_detail_fade_registered = false;

    void add_child(GameObject* child);
    void remove_child(GameObject* child);
    void set_mesh(RefObject* mesh);
    void set_entity_message_delegate(EntityMessageDelegateInterface* delegate, bool recursive);
    void reset_local_bounds();
    void set_has_parts(bool has_parts);
    void set_world(Matrix4x3rm<float> const& matrix, bool uniform_scale);
    void collect_visible(ViewState const& view, std::uint32_t plane_mask, VisibleObjectList& items) const;
    void collect_occlusion_objects(ViewState const& view, std::uint32_t plane_mask, SoftwareOcclusionState* state) const;
    void render_visible(ViewState const& view, std::uint32_t plane_mask);
    void render_tree(ViewState const* view, bool recursive);
    void set_hidden(bool hidden);
    void set_render_layers(std::uint32_t layers);
    void apply_render_layers();
    std::uint32_t slot_parameter(std::uint32_t index) const;
    AxisAlignedBoundingBox axis_aligned_bounding_box() const {
        return {.center = bounding_box.center, .half_extents = bounding_box.half_extents};
    }
    void set_sky_light_factor(float factor, bool recursive);
    bool custom_parameter(std::uint32_t index, Vector4<float>& value) const;
    void set_custom_parameter(std::uint32_t index, Vector4<float> const& value);
    void set_rotation_angle(float angle);
    void set_animation_frame(std::uint32_t frame);
    void root_translation(Vector3<float>& translation) const;
    void update_inverse_world() const;
    bool slot_integers(std::uint32_t slot, std::array<std::uint32_t, 4>& values) const;
    bool slot_floats(std::uint32_t slot, std::array<float, 4>& values) const;
    void set_slot_parameter(std::uint32_t index, std::uint32_t value);
    void set_slot_integers(std::uint32_t slot, std::array<std::uint32_t, 4> const& values);
    void set_slot_floats(std::uint32_t slot, std::array<float, 4> const& values);
    float rotation_angle() const;
    void set_engine_state_bit(std::uint32_t bit, bool value, bool recursive);
    void enable_engine_state_bit(std::uint32_t bit);
    void disable_engine_state_bit(std::uint32_t bit);
    void clear_engine_state_bits();
    Octree* query_octree() const;
    void reset_extra_data_states(bool recursive);
    void add_to_octree();
    void remove_from_octree();
    void accept(OctreeIterator* visitor);
    void update_bounds();
    void set_flags(GameObjectFlag const& replacement);
    bool update_level_of_detail_fade(LevelOfDetailFadeRequest* request);
    GameObjectFlags update_hierarchy(bool notify, bool deferred, std::int32_t bucket);
    void set_affected_by_lights(bool affected);
    void set_uses_light_state_bits(bool uses);
    std::uint32_t animation_frame() const;
    bool query_box(CollisionBox const* box, Vector3<float> const* direction, SceneQuery* query) const;
    bool query_sweep(AlignedSweep const* sweep, SceneQuery* query) const;
    bool find_or_create_angle_state(std::uint64_t view_index, ObjectAngleState* state, ObjectAngleSettings* settings) const;
    bool store_angle_state(ObjectAngleState const* state) const;
    void visit(IntersectionObject const* bounding_object, bool inside, void* iterator);
    void unregister_level_of_detail_fade();
    void assign_light_state_bits();
    void notify_object_inserted_into_octree(Octree const* octree, bool recursive);
    GameObjectCustomParameters* create_custom_parameters();
    GameObjectSlot const* find_slot_parameters(std::uint32_t slot) const;
    GameObjectSlot& slot_for(std::uint32_t key);
    bool passes_occlusion(SoftwareOcclusionState* state) const;
    bool intersect_collision(MeshBase* collision, RayIntersection* intersection, Vector3<float> const* origin, Vector3<float> const* direction);
    GameObject const* root_object() const;
    void refresh_light_state_bits(bool recursive);
    void notify_removed_from_octree(Octree const* octree, bool recursive);
    AxisAlignedBoundingBox enclosing_axis_aligned_box() const;
    bool inverse_world_ready() const;

private:
    static std::uint64_t state_bit_mask(std::uint32_t bit);
    bool trace_collision_mesh(MeshBase* collision, Vector3<float> const* origin, Vector3<float> const* direction, SceneQueryMode const* trace_flags,
                              float* maximum_distance, Vector3<float>* hit_position, Plane<float>* hit_plane, std::int32_t* hit_index);
};

std::array<SpinLock, 32>& inverse_world_locks();
std::array<SpinLock, 32>& deferred_update_locks();
std::array<std::vector<IntrusivePointer<GameObject>>, 32>& deferred_update_queues();
SpinLock& game_object_lock();
std::map<std::string, std::uint16_t, std::less<>>& game_object_type_identifiers();
void set_sky_light_factor_recursively(GameObject* object, float factor);
void process_deferred_updates();
LevelOfDetailFadeEntry* find_level_of_detail_fade_entry(std::unique_ptr<GameObjectExtraDataStates>& states, std::uint16_t key);
void update_level_of_detail_fade_entry(LevelOfDetailFadeRequest* request, LevelOfDetailFadeEntry* entry);
std::uint16_t slot_of_name(char const* name);

void const* game_object_interface_identifier();

}
