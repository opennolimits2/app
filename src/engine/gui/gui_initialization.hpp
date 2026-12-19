#pragma once

#include "engine/application_callback_handler.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_parameters.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/gui/custom_texture_set.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/matrix_state.hpp"
#include "engine/mouse_button.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "engine/gui/function_gui_timer_callback.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct JobState;
struct Renderer;
struct RendererContext;
struct Shader;
struct Texture;
struct FrameBuffer;

enum class CurrentMatricesFlag {
    camera_relative = 1u << 0,
    projection_only = 1u << 1,
    model_view_is_similarity = 1u << 2,
};
}

template <>
inline constexpr bool is_flag_enum<engine::CurrentMatricesFlag> = true;

namespace engine {
void end_dynamic_draw(DynamicDraw* dynamic_draw);
MatrixStateBit& projection_state_bits();
}

namespace engine::gui {
struct CustomTextureSet;
struct Graphics;
struct GuiQuad;
struct TextureGlyph;
struct Skin;
struct SkinData;
struct WindowFocusState;

enum class ButtonRepeatPhase {
    idle,
    initial_delay,
    repeating,
};

struct ButtonRepeat {
    std::uint32_t time = 0;
    ButtonRepeatPhase phase = ButtonRepeatPhase::idle;
    bool release_pending = false;
};

struct MouseState {
    bool tracking = false;
    std::array<std::uint8_t, 3> buttons_down = {};
    Vector3<float> position;
    Vector3<float> direction;
    Vector2<float> stick;
};

struct MouseButtonMasks {
    MouseButtonMask current{};
    MouseButtonMask previous{};
    MouseButtonMask pressed{};
    MouseButtonMask released{};
};

struct GuiMaterial {
    std::shared_ptr<Shader> blended;
    std::shared_ptr<Shader> opaque;
    std::shared_ptr<Shader> video;
};

struct GuiRendererData {
    std::array<GuiMaterial, 3> materials{};
};

bool create_gui_material(void* unused, JobState& job, GuiMaterial* material, bool head_mounted_mode, bool linear_blending, bool always_on_top);

struct GuiRenderer {
    std::unique_ptr<GuiRendererData> data;
    DynamicDraw* dynamic_draw = nullptr;
    RendererContext* context = nullptr;
    Vector2<float> scale{1.0f, 1.0f};
    Matrix4x4<float> projection{{Vector4<float>{1.0f, 0.0f, 0.0f, 0.0f}, Vector4<float>{0.0f, 1.0f, 0.0f, 0.0f}, Vector4<float>{0.0f, 0.0f, 1.0f, 0.0f},
                                 Vector4<float>{0.0f, 0.0f, 0.0f, 1.0f}}};
    Matrix4x3rm<float> transform = Matrix4x3rm<float>::identity();
    Rect viewport_state;
    Vector2<float> cylinder_center;
    float cylinder_angular_scale = 0.0f;
    float depth = 0.0f;
    DrawMode draw_mode = DrawMode::none;
    bool overlay_requested = false;
    bool overlay_pass = false;
    bool view_is_similarity = true;
    bool head_mounted_view = false;

    GuiRenderer();
    GuiRenderer(GuiRenderer const&) = delete;
    GuiRenderer& operator=(GuiRenderer const&) = delete;
    ~GuiRenderer();
    bool initialize(JobState& job, bool head_mounted_mode);
    void begin(RendererContext* render_context, GuiParameters const* parameters, GuiRenderParameters const* render_parameters, bool overlay);
    void end();
    void set_overlay_pass(bool pass);
    void set_draw_mode(DrawMode mode, std::uint8_t alpha, void* font);
    void emit_quad(DynamicDraw* target, GuiQuad const* quad);
    void begin_text_quads(void* font);
    void end_text_quads();
    void set_text_style(std::uint32_t color, float new_depth);
    void draw_glyph(TextureGlyph const* glyph, Vector2<float>* pen, float glyph_scale);
    void begin_textured_quads(std::shared_ptr<Texture> const& texture);
    void end_textured_quads();
    void draw_rect_quad(Vector2<float> const* position, Vector2<float> const* size);
    void blit_frame_buffer(FrameBuffer* source, std::int32_t x, std::int32_t y, Size const* size, Point const* destination);
    void draw_tile_bitmap(WindowFocusState* bitmap, Vector3<float> const* position, bool linear_filtering, std::uint8_t alpha, float zoom);
    void draw_custom_texture_set(CustomTextureSet* set, Vector3<float> const* position, std::uint8_t alpha, float width, float height);

private:
    static Vector2<float> blended_coordinates(Vector2<float> first, Vector2<float> second, float first_weight, float second_weight);
};

bool initialize(JobState& job, GuiParameters const& parameters);
void deinitialize(JobState& job);
void tick_timers(std::uint32_t time);
IntrusivePointer<FunctionGuiTimerCallback> make_function_timer_callback(GuiTimerFunction function);
void register_timer(GuiTimerCallback* timer);
void unregister_timer(GuiTimerCallback* timer);
void register_repaint_listener(RefObject* listener);
void unregister_repaint_listener(RefObject* listener);
inline bool timers_changed_storage = false;
inline bool head_mounted_gui_input_active = false;
bool mouse_tracking();
inline bool repaint_listeners_stopped = false;
inline bool head_mounted_gui_storage = false;
inline bool head_mounted_gui_pending_storage = false;
inline ApplicationActivation mutable_application_active = ApplicationActivation::deactivated;
inline std::uint8_t mouse_mode_storage = 0;
SystemCursorType& mouse_cursor_shape();
std::uint32_t& tracked_view_generation();
std::array<ButtonRepeat, 8>& button_repeats();
std::vector<std::uint8_t>& held_keys();
MouseState& mouse_state();
void set_mouse_state(MouseState const* state);
MouseButtonMasks& mouse_button_masks();
Vector2<float>& tracked_stick_input();
inline std::int32_t wait_cursor_depth = 0;
inline std::uint32_t start_milliseconds_storage = 0;
void end_gui_material_pass(void* material);
Vector3<float> const& tracked_pointer_origin();
Vector3<float> const& tracked_pointer_direction();

void* gui_material_pass();
Rect const& gui_viewport_state();
}
