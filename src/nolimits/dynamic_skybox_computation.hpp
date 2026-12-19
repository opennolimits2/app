#pragma once

#include "engine/background_job.hpp"
#include "engine/float_curve.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/dynamic_skybox_runnable.hpp"
#include "nolimits/sky_model.hpp"

#include <cstdint>
#include <memory>

namespace engine {
struct Material;
struct RendererContext;
struct Shader;
struct ShaderProgram;
struct Texture;
struct ViewState;
}

namespace nolimits {
struct DynamicSkyboxComputation;
struct Park;

struct DynamicSkyboxComputation {
    Park const* sky_park = nullptr;
    std::unique_ptr<std::uint32_t[]> face_pixels;
    std::shared_ptr<engine::Shader> blended_texture_shader;
    std::shared_ptr<engine::Shader> single_texture_shader;
    std::shared_ptr<engine::Texture> loaded_texture;
    std::shared_ptr<engine::Texture> face_texture;
    engine::FloatCurve horizon_fade;
    engine::FloatCurve fog_fade;
    engine::IntrusivePointer<DynamicSkyboxRunnable> runnable;
    double brightness = 0;
    double tint_amount = 0;
    engine::FloatCurve luminance_curve;
    engine::FloatCurve clear_sun_parameter_curve;
    engine::FloatCurve tinted_sun_parameter_curve;
    engine::FloatCurve fog_sun_parameter_curve;
    engine::Vector3<float> sun_direction;
    engine::Vector3<float> requested_fog_color;
    float fog_input = 0;
    engine::Vector3<float> fog_color;
    float lower_face_fraction = 0;
    float fade = 0;
    std::int32_t face_size = 0;
    std::int32_t pending_frames = 0;
    DynamicSkyboxState state = DynamicSkyboxState::idle;
    bool blue_first = false;
    bool clips_lower_faces = false;
    bool runnable_active = false;
    bool change_pending = false;
    std::uint8_t dirty_faces = 0;
    bool upload_pending = false;
    bool sky_changed = false;

    DynamicSkyboxComputation(engine::JobState& job, Park* park, bool upper_half, float first);
    DynamicSkyboxComputation(DynamicSkyboxComputation const&) = delete;
    DynamicSkyboxComputation& operator=(DynamicSkyboxComputation const&) = delete;
    ~DynamicSkyboxComputation();
    void initialize_curves();
    void sky_color(engine::Vector3<float> const& direction, engine::Vector3<float>& color) const;
    void compute_face_bgra(std::int32_t face, std::int32_t first_row, std::int32_t last_row) const;
    void compute_face_rgba(std::int32_t face, std::int32_t first_row, std::int32_t last_row) const;
    void prepare();
    std::int32_t clipped_rows() const;
    void compute();
    bool runnable_finished() const;
    void wait_for_runnable();
    void update(bool forced, float tint, engine::Vector3<float> const* requested_sun_direction, engine::Vector3<float> const* fog,
                float requested_fog_input);
    void upload_faces(engine::RendererContext* context);
    void render(engine::RendererContext* context, engine::ViewState* view_state);

private:
    template <bool blue_first_order>
    void compute_face(std::int32_t face, std::int32_t first_row, std::int32_t last_row) const;
    static std::shared_ptr<engine::Shader> create_sky_shader(engine::JobState& job, engine::Material* material, std::shared_ptr<engine::ShaderProgram> const& program,
                                                           char const* core);
    static std::shared_ptr<engine::ShaderProgram> make_sky_program();
};
}
