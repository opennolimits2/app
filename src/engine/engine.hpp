#pragma once

#include "engine/game_object.hpp"
#include "engine/intersection_object.hpp"
#include "engine/octree_iterator.hpp"
#include "engine/time_service.hpp"
#include "engine/vector.hpp"
#include "engine/visible_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct Benaphore;
struct Entity;
struct Frustum;
struct GameObject;
struct LightBoundingObject;
struct LightEntity;
struct Octree;
struct VisibleObject;
struct TickEntityData;
struct ViewState;

struct LevelOfDetailFade {
    GameObject* object = nullptr;
    std::size_t references = 0;
};

inline float shader_time = 0.0f;
inline float previous_shader_time = 0.0f;
inline float previous_wind_time = 0.0f;
inline Vector4<float> previous_wind_wave_phases = {};
float& wind_time();
float& wind_speed();
Vector2<float>& wind_direction();
Vector2<float>& wind_secondary_direction();
Vector2<float>& wind_offset();
Vector4<float>& wind_wave_phases();
Vector4<float>& wind_wave_vector();

void update_wind_animation(bool frozen);
void reset_wind_animation();

inline bool ticking_entities = false;
std::vector<Entity*>& tick_entities_registry();
std::vector<Entity*>& parallel_tick_entities_registry();
inline std::int32_t engine_thread_count = 0;
void tick_entities(TickEntityData const& data);

Benaphore& entity_registry_lock();
std::vector<LevelOfDetailFade>& level_of_detail_fades();
void insert_tick_entity(std::vector<Entity*>& sequential, std::vector<Entity*>& parallel, Entity* entity, bool parallel_tick);
void erase_tick_entity(std::vector<Entity*>& sequential, std::vector<Entity*>& parallel, Entity* entity);
void insert_level_of_detail_fade(std::vector<LevelOfDetailFade>& fades, GameObject* object);
void erase_level_of_detail_fade(std::vector<LevelOfDetailFade>& fades, GameObject* object);
void register_tick_entity(Entity* entity, bool parallel_tick);
void unregister_tick_entity(Entity* entity);
void register_level_of_detail_fade(GameObject* object);
bool advance_level_of_detail_fades(float seconds);

inline std::size_t entities_size = 0;
inline std::size_t free_entity_slots = 0;
std::vector<IntrusivePointer<Entity>>& entities();
Benaphore& entity_id_lock();
void insert_entity(std::vector<IntrusivePointer<Entity>>& registered, std::size_t& size, std::size_t& free_slots, Entity* entity);
IntrusivePointer<Entity> erase_entity(std::vector<IntrusivePointer<Entity>>& registered, std::size_t& size, std::size_t& free_slots, Entity* entity,
                                      std::uint32_t id);
std::uint32_t entity_id_for_name(std::string const& name);
void entity_ids_for_name(char const* name, std::vector<std::uint32_t>& ids);
Entity* entity_at_identifier(std::uint32_t identifier);

inline bool in_render = false;
std::unique_ptr<Octree>& light_octree_storage();
Octree* light_octree();

struct ShadowLightCandidate {
    LightEntity* light = nullptr;
    float distance_squared = 0;
    float priority_distance_squared = 0;
};

void add_light(LightEntity* light);
void remove_light(LightEntity* light);
std::vector<Octree*>& octrees();

enum class PlaneSideTest : std::uint8_t {
    none = 0,
    side_zero = 1,
    side_not_positive = 2,
    side_negative = 3,
    side_nonzero = 4,
    side_positive = 5,
    side_not_negative = 6,
};

void apply_water_lighting(Vector3<float> const* color, Vector4<float> const* direction, float strength);
std::array<std::vector<IntrusivePointer<LightEntity>>, 3>& light_entity_lists();

}
