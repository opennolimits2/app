#pragma once

#include "nolimits/command_receiver.hpp"
#include "nolimits/observed_object.hpp"
#include "nolimits/command.hpp"
#include "engine/entity.hpp"
#include "nolimits/day_sim_light.hpp"
#include "nolimits/lambda_pick_object_iterator.hpp"
#include "engine/cube_map.hpp"
#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/light.hpp"
#include "engine/matrix.hpp"
#include "engine/mutex.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/park_overlay.hpp"
#include "nolimits/terrain_owner.hpp"
#include "nolimits/used_pack.hpp"
#include "engine/sun_entity.hpp"
#include "engine/vector.hpp"
#include "nolimits/version_number.hpp"
#include "nolimits/sky_reference.hpp"
#include "nolimits/station_synchronizer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace engine {

struct Bitmap;
struct DynamicCloudsObject;
struct DynamicCloudsSettings;
enum class ViewPassType : std::uint8_t;
struct File;
struct JobState;
struct Model;
struct RenderMovingObject;
struct RendererContext;
struct Texture;
struct ViewState;

}

namespace nolimits {

enum class EncodeNormalMode;
struct CoasterStyleSettings;
struct BackgroundGenerator;
struct EnvironmentObject;
struct NoLimits2ParkFile;
struct NLSceneObject;
struct NLSection;
struct NLTrackPos;
enum class PickVisitMode {
    single,
    every_pick,
};

struct NLCoaster;
struct SceneObjectInstance;
struct SupportPrefab;
struct ViewOrigin;

struct Background;
struct DynamicDaySimManager;
struct Environment;
struct Paths;
struct ParkOwnedObject;
struct Terrain;
struct WeatherManager;

struct ParkRegisteredObject {
    engine::RefObject ref_object;
    void* owner = nullptr;
};

struct ParkNamedObject {
    std::shared_ptr<void> pointer;
    std::string name;
};

enum class ParkChange {
    scene_object_instances = 1u << 0,
    terrain_rect = 1u << 1,
    terrain_edited = 1u << 2,
    terrain_settings = 1u << 3,
    coasters = 1u << 4,
    environment = 1u << 5,
    park_settings = 1u << 6,
    paths = 1u << 9,
};

enum class InitialView {
    ride_first_train = 0,
    ride_closest_train = 1,
    fly = 2,
    walk = 3,
};

enum class LoadingPanelPosition {
    center = 0,
    bottom = 1,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::ParkChange> = true;

namespace nolimits {
struct Park : engine::Entity, CommandReceiver, ObservedObject {
    bool modified = false;
    std::unique_ptr<std::vector<UsedPack>> change_list = std::make_unique<std::vector<UsedPack>>();
    ParkChange changes{};
    ParkChange previous_changes{};
    engine::gui::Rect changed_terrain_rect{};
    std::array<ParkOverlay, 5> overlays;
    bool changes_enabled = true;
    bool changes_pending = false;
    bool ready = true;
    bool scene_attached = false;
    std::vector<engine::IntrusivePointer<NLCoaster>> coasters;
    std::vector<engine::IntrusivePointer<SceneObjectInstance>> scene_object_instances;
    std::vector<engine::IntrusivePointer<SceneObjectInstance>> coaster_scene_object_instances;
    std::vector<engine::IntrusivePointer<ParkRegisteredObject>> registered_objects;
    std::string author;
    std::string description;
    engine::FilePath preview_image_value;
    LoadingPanelPosition loading_panel_type = LoadingPanelPosition::bottom;
    VersionNumber info_version;
    bool demo_compatible = false;
    TerrainOwner terrain;
    engine::IntrusivePointer<engine::SunEntity> sun;
    engine::IntrusivePointer<engine::RefObject> moon;
    std::unique_ptr<SkyReference> sky_object;
    engine::IntrusivePointer<DynamicDaySimManager> day_sim;
    std::unique_ptr<ParkOwnedObject> owned_object;
    std::unique_ptr<Background> background;
    std::shared_ptr<engine::Texture> first_global_texture;
    std::shared_ptr<engine::Texture> second_global_texture;
    engine::IntrusivePointer<engine::RefObject> water;
    engine::IntrusivePointer<engine::LightEntity> sun_light;
    std::unique_ptr<engine::CubeMap> sky_cube_map;
    engine::FilePath environment_path_value;
    std::unique_ptr<Environment> environment;
    engine::IntrusivePointer<WeatherManager> weather;
    engine::Vector3<float> sky_color_fractions{};
    std::int32_t selected_coaster_index = -1;
    float initial_yaw = 0;
    float initial_pitch = 0;
    engine::Vector3<float> initial_position{};
    bool initial_position_enabled = false;
    InitialView initial_view = InitialView::ride_first_train;
    std::vector<engine::IntrusivePointer<SceneObjectInstance>> background_scene_objects;
    float background_boundary = 0;
    float background_view_distance = 0;
    std::array<engine::IntrusivePointer<engine::RefObject>, 0x3> retained_objects;
    bool destroying = false;
    bool read_only = false;
    bool date_override_enabled = false;
    bool weather_override_enabled = false;
    std::array<std::uint8_t, 0x4> override_date;
    float override_rain = 0;
    float override_snow = 0;
    float override_fog = 0;
    float override_wind = 0;
    float override_cloud = 0;
    float override_overcast = 0;
    float override_thunder = 0;
    DaySimLight light_settings;
    std::unique_ptr<StationSynchronizer> station_synchronizer;
    engine::Mutex station_synchronizer_mutex;
    std::map<std::string, std::unique_ptr<SupportPrefab>> support_prefabs;
    std::unique_ptr<Paths> paths;
    std::vector<ParkNamedObject> named_objects;
    engine::FilePath file_path_value;
    engine::FilePath park_file_value;

    engine::FilePath& preview_image() {
        return preview_image_value;
    }

    engine::FilePath& environment_path() {
        return environment_path_value;
    }

    engine::FilePath const& file_path() const;
    engine::FilePath const& park_file() const;
    void set_base_directory(engine::FilePath const& path);
    void set_park_file(engine::FilePath const& path);
    static Park* instance();

    Park();
    ~Park() override;
    bool handle_message(void* message) override;
    bool name(std::string* text) override;
    void undo_state_changed() override;
    void command_executed(NLCommand* command, bool undone) override;
    bool load(engine::JobState& job, engine::File* file, bool coasters_only, bool from_package);
    bool load_from_path(engine::JobState& job, engine::FilePath const& path, bool coasters_only, bool from_package);
    void create_environment(engine::JobState& job, bool from_package);
    void create_sun_light();
    void create_sun(engine::JobState& job);
    void create_moon(engine::JobState& job);
    void create_atmosphere(engine::JobState& job);
    void create_terrain(engine::JobState& job);
    TerrainOwner replace_terrain(TerrainOwner& replacement);
    SupportPrefab* support_template_or_prefab(engine::JobState& job_state, engine::FilePath const& path);
    void freeze_coasters(engine::JobState& job);
    std::int32_t coaster_index(NLCoaster const* coaster) const;
    void set_selected_coaster_index(std::int32_t index);
    bool exchange_state_flag(bool enabled);
    engine::IntrusivePointer<NLCoaster> retain_coaster(std::int32_t index);
    Paths* path_collection() const;
    NLSection* find_station_section(std::int32_t station_index) const;
    void reset();
    engine::ErrorObjectReference read_chunks(engine::JobState& job, engine::File* file, NoLimits2ParkFile* park_file, bool coasters_only,
                                           bool from_package);
    void write_chunks(engine::JobState& job, engine::FilePath const& path, NoLimits2ParkFile* park_file, bool collect_packs);

    void update_station_synchronizer(float time_step);
    void add_changed_terrain_rect(engine::gui::Rect const* region);
    void update_changes(NLCommand* command);
    void clear_station_ready(NLSection const* section);
    void set_station_ready(NLSection const* section);
    bool synchronized_stations_ready(NLSection const* section);
    bool find_sound_environment(std::int32_t zone, engine::Vector3<float> const& position, std::int32_t& index, float& strength) const;
    void set_initial_position(bool enabled, engine::Vector3<float> const& position, float yaw, float pitch);
    void set_initial_view(InitialView view);
    SceneObjectInstance* scene_object_instance_at(std::int32_t index) const;
    std::int32_t scene_object_instance_index(SceneObjectInstance const* instance) const;
    void mark_scene_object_instance_changed(SceneObjectInstance* instance);
    void insert_scene_object_instance(std::int32_t index, SceneObjectInstance* instance);
    void remove_scene_object_instance(std::int32_t index);
    void add_coaster_scene_object_instance(SceneObjectInstance* instance);
    void remove_coaster_scene_object_instance(SceneObjectInstance* instance);
    float sun_elevation() const;
    void detach_from_scene();
    void attach_to_scene();
    engine::RefObject* first_cloud_object(bool* shared_with_first_retained) const;
    void cloud_layer_transform(engine::Vector3<float> const* camera_position, engine::Matrix4x3rm<float>* transform, bool* uniform_scale) const;
    void create_background_ground(engine::JobState& job, BackgroundGenerator& generator);
    void build_background_scene_objects(engine::JobState& job);
    void recreate_background(engine::JobState& job);
    void release_coaster_references();
    void begin_undo_group(engine::JobState* job);
    void end_undo_group(engine::JobState* job, char const* name);
    void collect_used_scene_objects(std::vector<std::shared_ptr<NLSceneObject>>* scene_objects, bool sorted);
    bool reset_edit_session();
    bool apply_edit_view_mask(std::uint32_t const* mask);
    void apply_lambda_pick_object_iterator(PickVisitMode mode, PickObjectCallback* callback);
    bool view_above_water(engine::ViewState const* view_state) const;
    ViewOrigin start_view_origin() const;
    void collect_used_packs(engine::JobState& job, engine::FilePath const& directory, engine::FilePath const& path);
    bool rebuild(NLCommand* command);
    void insert_coaster(std::int32_t index, NLCoaster* coaster);
    void remove_coaster(NLCoaster* coaster);
    void set_environment_path(engine::FilePath const& path);
    void date_override(bool* enabled, std::array<std::uint8_t, 4>* date) const;
    void set_date_override(bool enabled, std::array<std::uint8_t, 4> const* date);
    void weather_override(bool* enabled, float* rain, float* snow, float* wind, float* fog, float* cloud, float* overcast, float* thunder) const;
    void set_weather_override(bool enabled, float rain, float snow, float wind, float fog, float cloud, float overcast, float thunder);
    void apply_date_override();
    void prepare_render(engine::RendererContext* context);
    void prepare_for_play();
    bool write_file(engine::JobState* job, engine::File* file, std::vector<UsedPack> const* used_packs, bool collect_packs);
    std::int64_t find_pick_object_index(void* object);
    void* pick_object_at_index(std::int64_t index);
    void apply_visitor(PickVisitMode mode, PickObjectIterator* visitor);
    engine::IntrusivePointer<engine::RefObject> find_nearest_coaster(engine::Vector3<float> const* position, float maximum_distance, bool require_trains, std::int32_t unused_argument,
                                           bool prefilter_by_distance, NLTrackPos* nearest_point);
    void build_station_synchronizer(engine::JobState* job);
    void update_rendered(bool playing, bool redraw);
    std::shared_ptr<NLSceneObject> load_scene_object(engine::JobState& job, engine::FilePath const& path, std::int32_t load_mode,
                                                     CoasterStyleSettings const* options, std::int32_t* result);
    bool sky_fog(float* density, engine::Vector4<float>* color);
    void create_ground_object(engine::JobState& job, BackgroundGenerator& generator, engine::Model* ground_model, engine::Bitmap* ground_bitmap,
                              engine::Bitmap* normal_bitmap, EncodeNormalMode mode);
    void create_water_object(engine::JobState& job, engine::Model* water_model);
    static engine::IntrusivePointer<engine::RefObject> create_model_object(engine::JobState& job, engine::Model* model);
    void register_background_object(engine::RefObject* object);
    void build_cloud_layer(engine::JobState& job, std::size_t index);
    void build_dynamic_clouds(engine::JobState& job, engine::DynamicCloudsSettings const* saved_settings);
    void extend_with_retained(std::size_t slot);
    void load_background_plants(engine::JobState& job, BackgroundGenerator& generator);
    void release_background_scene_objects();
    void place_background_objects(engine::JobState& job, BackgroundGenerator& generator);
    bool deselect_pick_objects(std::uint32_t mask);
    void update_clouds(engine::DynamicCloudsObject* clouds, bool playing, bool redraw);
    void create_ground_textures(engine::Bitmap* ground_bitmap, engine::Bitmap* normal_bitmap, EncodeNormalMode mode);
    void place_background_object(engine::JobState& job, BackgroundGenerator& generator, EnvironmentObject const& object, NLSceneObject* scene_object);
    bool coaster_index_valid(std::int32_t index) const;
    SceneObjectInstance* valid_scene_object_instance(std::int32_t index) const;
    SceneObjectInstance* single_selected_scene_object_instance(std::int32_t* index) const;
    bool control_panel_position_obstructed(engine::Matrix4x3rm<float> const* frame);
    void render_background_object_trees(engine::ViewState* view_state) const;
    void render_water_tree(engine::ViewState* view_state, engine::ViewPassType pass_type) const;
    void apply_environment();
    bool load_park_file(engine::JobState& job, engine::FilePath const& path, engine::File* file);
    bool load_park_package(engine::JobState& job, engine::FilePath const& path);
    void mark_terrain_edited();
    std::vector<engine::IntrusivePointer<NLCoaster>> detach_coasters_from_terrain(engine::JobState* job);
    void attach_coasters_to_terrain(engine::JobState* job, std::vector<engine::IntrusivePointer<NLCoaster>> const& detached);
    void export_terrain_layer_material(std::int32_t layer_index);
    void remove_inserted_point(std::int32_t coaster_index, std::int32_t custom_track_index, std::int32_t inserted_index);
};

}
