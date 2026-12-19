#pragma once

#include "engine/background_job.hpp"
#include "engine/frame_render_helper.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/procedural_water_bump_helper.hpp"
#include "engine/renderer.hpp"
#include "engine/shared_resource.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace engine {
struct CubeMap;
struct DeformVerticesStage;
struct EnvParam;
struct MainView;
struct RefObject;
struct RendererContext;
struct RenderProgramEnvParams;
struct FilePath;
struct ShaderDefines;
struct TexUnit;
struct TickEntityData;
struct Texture;
struct ViewState;
struct ReadColorPixelsCache;

std::weak_ptr<FrameRenderHelper>& frame_render_helper();

struct ReflectionCubeMapHelper;
struct ReflectionCubeMapMipmapJob;

using ReflectionCubeMapRender = std::function<bool(engine::RendererContext&, ReflectionCubeMapHelper&, std::int32_t)>;

enum class ReflectionCubeMapUpdateState : std::uint8_t {
    idle = 0,
    render_face = 1,
    wait_before_read = 2,
    start_read = 3,
    wait_for_read = 4,
    finish_read = 5,
    start_mipmap_job = 6,
    wait_for_mipmap_job = 7,
    upload_faces = 8,
};

struct ReflectionCubeMapHelper : engine::SharedResource {
    ReflectionCubeMapHelper();
    ~ReflectionCubeMapHelper() override;

    std::unique_ptr<engine::MainView> view;
    std::unique_ptr<ReadColorPixelsCache> pixel_buffer;
    std::shared_ptr<engine::Texture> cube_map;
    std::shared_ptr<engine::Texture> brdf_lookup_texture;
    std::unique_ptr<engine::CubeMap> source_cube_map;
    engine::IntrusivePointer<ReflectionCubeMapMipmapJob> mipmap_job;
    std::int32_t resolution = 0;
    std::int32_t capture_face = 0;
    engine::Vector3<float> capture_position;
    std::uint32_t last_update_milliseconds = 0;
    std::int32_t progress = 0;
    std::int32_t wait_frames = 0;
    ReflectionCubeMapUpdateState state = ReflectionCubeMapUpdateState::idle;
    bool capability_flag = false;
    bool inverted_capability_flag = false;
    bool immediate_capture = false;
    bool incremental_update = false;
    bool job_running = false;
    bool up_to_date = false;

    bool initialize();
    void request_update(std::uint32_t time, std::uint32_t interval);
    void update(engine::RendererContext* context, std::uint32_t time, ReflectionCubeMapRender const& render);
    void abort_update(engine::RendererContext* context);
    void start_mipmap_job(std::int32_t blur_count);
    void wait_for_mipmap_job();
    void store_face(std::uint8_t const* pixels, std::uint32_t face, std::int32_t size);
    void render_view(engine::RendererContext* context, engine::ViewState* view_state) const;
    bool start_capture_read(engine::RendererContext* context, bool asynchronous);
    bool finish_capture_read(engine::RendererContext* context);
    engine::Texture* upload_captured_faces(engine::RendererContext* context);
};

std::shared_ptr<FrameRenderHelper> shared_frame_render_helper();
std::weak_ptr<ReflectionCubeMapHelper>& reflection_cube_map_helper();
std::shared_ptr<ReflectionCubeMapHelper> shared_reflection_cube_map_helper();

void set_move_deform_parameters(EnvParam& parameter, DeformVerticesStage const& stage);
void set_tree_it_wind_parameters(EnvParam& parameter, DeformVerticesStage const& stage);
}
