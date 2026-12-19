#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/vector.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/shared_resource.hpp"
#include "nolimits/scene_object_clip.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/coaster_style_settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

namespace engine {
struct GameObject;
struct JobState;
struct SceneLoadOptions;
struct Model;
struct RefObject;
struct ShaderProgram;
}

namespace nolimits {
struct FinalRenderModelFlags;
struct Park;
struct SceneObjectInstance;
struct SceneObjectInstanceArguments;

struct NLSceneObject : engine::SharedResource, std::enable_shared_from_this<NLSceneObject> {
    NLSceneObject(engine::FilePath const& requested_path, Park* owner_park, std::uint8_t requested_load_mode, CoasterStyleSettings const* options,
                  std::uint8_t load_request_flag);
    ~NLSceneObject() override;
    void const* query_interface(void const* identifier) const override;

    static constexpr std::uint8_t request_flag_double_sided_materials = 0x20;

    engine::AxisAlignedBoundingBox bounding_box;
    engine::Vector3<float> origin;
    SceneObjectData data;
    Park* park = nullptr;
    engine::FilePath path;
    engine::IntrusivePointer<engine::GameObject> root_object;
    engine::IntrusivePointer<engine::Model> reference;
    std::unique_ptr<CoasterStyleSettings> load_options;
    engine::OccluderMeshList occluders;
    engine::Matrix4x3rm<float> transform;
    std::uint32_t instance_count = 0;
    std::uint8_t load_flags = 0;
    std::uint8_t load_request_flag = 0;
    std::uint8_t load_mode = 0;

    bool matches(engine::FilePath const& requested_path, CoasterStyleSettings const* requested_options, std::uint8_t const& requested_flag) const;
    void replace_materials(engine::JobState* job, engine::Model* model, std::map<std::string, engine::FilePath> const& files) const;
    bool initialize(engine::JobState* job);
    engine::IntrusivePointer<SceneObjectInstance> create_instance(engine::JobState* job, SceneObjectInstanceArguments const* arguments);
    bool can_be_instanced(engine::Model const* model) const;
    engine::Model* archive_model() const;

    static std::shared_ptr<NLSceneObject> create(engine::FilePath const& path, Park* park, std::int32_t load_mode, CoasterStyleSettings const* options,
                                                 std::uint8_t const* load_request_flag);

private:
    static float random_rotation(float range);
    void reset_transform();
    void apply_transform();
    void apply_style_settings(engine::JobState& job, engine::Model* model, FinalRenderModelFlags& flags) const;
    void load_lod_models(engine::JobState& job, engine::IntrusivePointer<engine::Model>& model, engine::SceneLoadOptions& options, FinalRenderModelFlags& flags);
    void build_lights(engine::JobState& job, engine::IntrusivePointer<engine::Model>& model);
    void create_root_object(engine::JobState& job, engine::IntrusivePointer<engine::Model>& model);
    bool load_scene_object_content(engine::JobState& job, FinalRenderModelFlags& flags, engine::IntrusivePointer<engine::Model>& model);
};

void const* scene_object_interface_identifier();

bool check_unique_lod_names(engine::FilePath const* path, engine::Model* model, bool base_lod, bool base_single_mesh, bool* single_mesh);
void apply_lod_clips(engine::FilePath const* path, engine::Model* model, std::vector<SceneObjectClip>* clips, bool apply_fade);

}
