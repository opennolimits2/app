#include "nolimits/play_view_preparation.hpp"

#include "engine/allege.hpp"
#include "nolimits/frame_services.hpp"
#include "nolimits/frame_averager.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/play_view_controller.hpp"
#include "nolimits/play_view.hpp"
#include "engine/ray.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/render_frame_parameters.hpp"
#include "nolimits/render_scene.hpp"
#include "engine/renderer.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/settings.hpp"
#include "engine/sound_layer.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/system.hpp"
#include "engine/view_state.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace nolimits {

namespace {

constexpr float DEFAULT_EYE_OFFSET = 0.0325f;
constexpr auto WIND_GAIN_LIMIT = 0.8f;
constexpr auto WIND_PITCH_LIMIT = 1.4f;
constexpr std::int32_t MINIMUM_STEREO_FIELD_OF_VIEW_DEGREES = 30;
constexpr float EYE_SEPARATION = 0.065f;
constexpr float FAR_DISTANCE = 2200.0f;
constexpr float FOCUS_SAMPLE_SCALE = 0.2f;
constexpr std::int32_t MINIMUM_PIXEL_CENTERED_EXTENT = 4;

engine::ViewSetupTiming frame_timing(engine::RenderFrameParameters const* parameters) {
    auto const milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds());
    return {.milliseconds = milliseconds, .sample_index = parameters->sample_index, .sample_identifier = parameters->sample_identifier};
}

float pixel_centered_tangent(std::int32_t extent) {
    auto const half = static_cast<std::int32_t>(static_cast<std::uint32_t>(extent) >> 1);
    auto const inner = static_cast<float>(half - 1);
    return static_cast<float>(std::tan(std::atan2(static_cast<double>(half), static_cast<double>(inner))));
}

}

void FrameAverager::default_stereo_parameters(engine::StereoParameters& stereo, engine::RenderFrameParameters const* parameters) {
    stereo.eye_offset = DEFAULT_EYE_OFFSET;
    auto const height = parameters->viewport.height;
    double aspect = 2.0;
    if (height >= 1) {
        auto const ratio = static_cast<float>(parameters->viewport.width) / static_cast<float>(height);
        auto const widened = static_cast<double>(ratio);
        aspect = widened + widened;
    }
    auto const degrees = settings_instance()->field_of_view_degrees - MINIMUM_STEREO_FIELD_OF_VIEW_DEGREES;
    auto const wide = static_cast<float>(degrees) / 60.0f;
    auto const narrow = 1.0f - wide;
    auto const vertical_extent = narrow * 0.5935f + wide * 2.0496f;
    auto const horizontal_extent = narrow * 0.7969f + wide * 1.7099f;
    auto const vertical = static_cast<double>(vertical_extent);
    auto const horizontal = static_cast<double>(horizontal_extent);
    auto vertical_tangent = horizontal / aspect;
    auto outer = horizontal + static_cast<double>(-EYE_SEPARATION);
    auto inner = horizontal + static_cast<double>(EYE_SEPARATION);
    outer = outer * 0.5;
    inner = inner * 0.5;
    outer = outer + outer;
    inner = inner + inner;
    outer = outer / vertical;
    inner = inner / vertical;
    auto const outer_tangent = static_cast<float>(outer);
    auto const inner_tangent = static_cast<float>(inner);
    stereo.eye_frustums[0].tangents.x = outer_tangent;
    stereo.eye_frustums[0].tangents.y = inner_tangent;
    vertical_tangent = vertical_tangent / vertical;
    auto const tangent = static_cast<float>(vertical_tangent);
    stereo.eye_frustums[0].tangents.z = tangent;
    stereo.eye_frustums[0].tangents.w = tangent;
    stereo.eye_frustums[1].tangents.x = inner_tangent;
    stereo.eye_frustums[1].tangents.y = outer_tangent;
    stereo.eye_frustums[1].tangents.z = tangent;
    stereo.eye_frustums[1].tangents.w = tangent;
}

namespace {

float pick_wider(float first, float second) {
    return second > first ? second : first;
}

}

void FrameAverager::focus_depth_of_field(engine::StereoViewSetup const* setup, float horizontal, float vertical) const {
    auto head_camera = setup->head_view;
    head_camera.invert_rigid();
    engine::RayIntersection intersection(std::numeric_limits<float>::max());
    engine::Vector3<float> const origin = {.x = head_camera.rows[0][3], .y = head_camera.rows[1][3], .z = head_camera.rows[2][3]};
    target_view_distance = FAR_DISTANCE;
    if (!samples.empty()) {
        auto const vertical_scale = vertical * FOCUS_SAMPLE_SCALE;
        auto const horizontal_scale = horizontal * FOCUS_SAMPLE_SCALE;
        auto const count = std::max<std::size_t>(samples.size(), 1);
        for (std::size_t index = 0; index < count; ++index) {
            auto const sample = samples[index];
            engine::Vector3<float> const local = {.x = horizontal_scale * sample.x, .y = vertical_scale * sample.y, .z = -1.0f};
            auto const direction = head_camera.rotate_vector(local);
            auto const length = std::sqrt(direction.z * direction.z + (direction.x * direction.x + direction.y * direction.y));
            engine::Vector3<float> normalized = {};
            if (!(length < 0x1p-22f)) {
                auto const inverse = 1.0f / length;
                normalized = {.x = direction.x * inverse, .y = direction.y * inverse, .z = direction.z * inverse};
            }
            intersection.distance = target_view_distance;
            engine::Ray const focus_ray = {.origin = origin, .direction = normalized};
            if (engine::intersect_scene(&intersection, &focus_ray) && intersection.distance < target_view_distance) {
                target_view_distance = intersection.distance;
            }
        }
    }
}

namespace {

void widen_tangents(engine::gui::Size const* size, engine::gui::Size const* render_size, engine::Vector4<float> const& secondary_tangents,
                    engine::Vector4<float>& tangents) {
    auto const left = secondary_tangents.x;
    auto right = secondary_tangents.y;
    auto const top = secondary_tangents.z;
    auto const bottom = secondary_tangents.w;
    auto const render_width = render_size->width;
    if (render_width == size->width && render_size->height == size->height) {
        tangents = secondary_tangents;
        return;
    }
    tangents.x = left;
    tangents.y = right;
    if (render_width >= 1) {
        auto const ratio = static_cast<float>(size->width) / static_cast<float>(render_width);
        if (ratio > 1.0f) {
            auto const spread = (ratio + -1.0f) * (right + left);
            auto const half = spread * 0.5f;
            tangents.x = left + half;
            right = right + half;
            tangents.y = right;
        }
    }
    tangents.z = top;
    tangents.w = bottom;
    auto const render_height = render_size->height;
    if (render_height < 1) {
        return;
    }
    auto const ratio = static_cast<float>(size->height) / static_cast<float>(render_height);
    if (!(ratio > 1.0f)) {
        return;
    }
    auto const spread = (top + bottom) * (ratio + -1.0f);
    auto const half = spread * 0.5f;
    tangents.z = top + half;
    tangents.w = bottom + half;
}

void head_relative_cube_view(engine::Matrix4x3rm<float>& view, engine::RenderFrameParameters const* parameters, engine::StereoViewSetup const* setup) {
    if (has_flag(parameters->frame_flags, engine::RenderFrameFlag::cube_map_position)) {
        auto const& position = parameters->cube_map_position;
        view.translate_locally(-position.x, -position.y, -position.z);
        return;
    }
    auto head_camera = setup->head_view;
    auto source = setup->head_view;
    if (setup->head_view_properties != 0) {
        source.invert_similarity_into(head_camera);
    } else {
        source.invert_affine_into(head_camera);
    }
    view.translate_locally(-head_camera.rows[0][3], -head_camera.rows[1][3], -head_camera.rows[2][3]);
}

void apply_cube_face(engine::Matrix4x3rm<float>& view, engine::CubeFace face, engine::RenderFrameParameters const* parameters, engine::StereoViewSetup* setup) {
    switch (face) {
    case engine::CubeFace::first_right:
        view.set_rotation_around_y(engine::radians(90.0f));
        head_relative_cube_view(view, parameters, setup);
        return;
    case engine::CubeFace::first_left:
        view.set_rotation_around_y(-engine::radians(90.0f));
        head_relative_cube_view(view, parameters, setup);
        return;
    case engine::CubeFace::first_down:
        view.set_rotation_around_x(-engine::radians(90.0f));
        head_relative_cube_view(view, parameters, setup);
        return;
    case engine::CubeFace::first_up:
        view.set_rotation_around_x(engine::radians(90.0f));
        head_relative_cube_view(view, parameters, setup);
        return;
    case engine::CubeFace::first_front:
        view = engine::Matrix4x3rm<float>::identity();
        head_relative_cube_view(view, parameters, setup);
        return;
    case engine::CubeFace::first_back:
        view.set_rotation_around_y(engine::radians(180.0f));
        head_relative_cube_view(view, parameters, setup);
        return;
    case engine::CubeFace::right:
        view.set_rotation_around_y(engine::radians(90.0f));
        break;
    case engine::CubeFace::left:
        view.set_rotation_around_y(-engine::radians(90.0f));
        break;
    case engine::CubeFace::down:
        view.set_rotation_around_x(-engine::radians(90.0f));
        break;
    case engine::CubeFace::up:
        view.set_rotation_around_x(engine::radians(90.0f));
        break;
    case engine::CubeFace::back:
        view.set_rotation_around_y(engine::radians(180.0f));
        break;
    default:
        view = engine::Matrix4x3rm<float>::identity();
        break;
    }
    view = view * setup->head_view;
}

}

void prepare_scene_frame() {
    if (head_mounted_frame_pending) {
        return;
    }
    head_mounted_frame_pending = true;
    auto* const display = engine::head_mounted_display();
    if (display == nullptr) {
        return;
    }
    if (display->active && display->asynchronous != engine::AsynchronousMode::synchronous) {
        head_mounted_frame_begun() = false;
        head_mounted_frame_asynchronous() = true;
        return;
    }
    head_mounted_frame_begun() = begin_head_mounted_frame(display);
    head_mounted_frame_asynchronous() = false;
    auto* const renderer = engine::Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    renderer->invalidate_render_state_cache();
}

void stop_wind_sound() {
    if (!wind_sound_playing) {
        return;
    }
    auto* const layer = engine::SoundLayer::instance();
    engine::SoundLayer* lock = nullptr;
    layer->set_gain(lock, static_cast<engine::SoundPlayHandle*>(wind_sound_handle.get()), 0.0f);
    layer->stop(lock, static_cast<engine::SoundPlayHandle*>(wind_sound_handle.get()));
    wind_sound_playing = false;
    if (lock != nullptr) {
        lock->unlock();
    }
}

void update_wind_sound(float speed) {
    auto* const handle = static_cast<engine::SoundPlayHandle*>(wind_sound_handle.get());
    if (handle == nullptr) {
        return;
    }
    float pitch = 1.0f;
    float gain = 0.0f;
    if (!simulation_paused_flag) {
        auto const magnitude = std::fabs(speed);
        auto const scaled_gain = speed * speed * 0.0011f;
        gain = WIND_GAIN_LIMIT < scaled_gain ? WIND_GAIN_LIMIT : scaled_gain;
        auto const candidate_pitch = magnitude * 0.0288f + 0.6f;
        pitch = !(candidate_pitch > WIND_PITCH_LIMIT) ? candidate_pitch : WIND_PITCH_LIMIT;
    }
    auto* const layer = engine::SoundLayer::instance();
    engine::SoundLayer* lock = nullptr;
    layer->set_pitch(lock, handle, pitch);
    layer->set_gain(lock, handle, gain);
    if (!wind_sound_playing) {
        layer->play(lock, handle, true);
        wind_sound_playing = true;
    }
    if (lock != nullptr) {
        lock->unlock();
    }
}

void FrameAverager::prepare_play_views(PlayViews* views, Play* play, engine::RenderFrameParameters* parameters, bool updates_wind_sound,
                                       engine::VirtualRealityDevice* display, engine::StereoViewSetup* setup, engine::ViewState* view_state) {
    engine::Matrix4x3rm<float> view;
    std::uint8_t view_properties = 0;
    auto custom_field_of_view = false;
    auto riding = false;
    auto field_of_view = 0.0f;
    auto zoom = 1.0f;
    if (views == nullptr) {
        view = engine::Matrix4x3rm<float>::identity();
        view_properties = 1;
    } else {
        auto& controller = views->own_view_controller;
        auto wind_sound_updated = false;
        if (controller.attaches_to_ride()) {
            auto* const ride = play != nullptr ? play->current_ride() : nullptr;
            if (ride == nullptr) {
                views->switch_to_fly_view(nullptr, 1);
            } else if (!controller.attach(ride)) {
                views->switch_to_fly_view(nullptr, 1);
            } else if (!updates_wind_sound) {
                riding = true;
            } else {
                double velocity = 0;
                wind_sound_updated = ride->train_velocity(&velocity);
                if (wind_sound_updated) {
                    update_wind_sound(static_cast<float>(velocity));
                }
                riding = true;
            }
        } else if (play != nullptr && controller.current_type == PlayViewType::target) {
            if (auto* const ride = play->current_ride(); ride != nullptr && ride->valid) {
                auto const target = ride->car_position;
                controller.set_target(target);
                if (controller.has_zoom() && !has_flag(parameters->frame_flags, engine::RenderFrameFlag::stereo)) {
                    field_of_view = controller.field_of_view();
                    zoom = controller.zoom();
                    custom_field_of_view = true;
                }
            }
        }
        if (updates_wind_sound && !wind_sound_updated) {
            stop_wind_sound();
        }
        controller.compute_camera();
        view = controller.camera_matrix;
        view_properties = controller.camera_valid;
        if (view_properties != 0) {
            view.invert_rigid();
        } else {
            auto const camera = controller.camera_matrix;
            camera.invert_affine_into(view);
        }
    }
    engine::StereoParameters stereo;
    stereo.eye_frustums[0].tangents = {};
    stereo.eye_frustums[1].tangents = {};
    stereo.eye_offset = DEFAULT_EYE_OFFSET;
    stereo.eye_frustums[0].display_eye = engine::MirrorMode::left_eye;
    stereo.eye_frustums[1].display_eye = engine::MirrorMode::right_eye;
    if (has_flag(parameters->frame_flags, engine::RenderFrameFlag::stereo)) {
        if (display != nullptr && has_flag(parameters->frame_flags, engine::RenderFrameFlag::head_mounted)) {
            ASSERT(head_mounted_frame_pending);
            std::array<engine::Vector4<float>, 2> tangents;
            display->eye_setup(nullptr, tangents.data());
            stereo.eye_frustums[0].display_eye = engine::MirrorMode::left_eye;
            stereo.eye_frustums[1].display_eye = engine::MirrorMode::right_eye;
            stereo.eye_frustums[0].tangents = tangents[0];
            stereo.eye_frustums[1].tangents = tangents[1];
        } else {
            default_stereo_parameters(stereo, parameters);
        }
    }
    auto const timing = frame_timing(parameters);
    auto const frame_flags = parameters->frame_flags;
    auto const* const stereo_parameters = has_flag(frame_flags, engine::RenderFrameFlag::stereo) ? &stereo : nullptr;
    auto* const head_mounted_display = has_flag(frame_flags, engine::RenderFrameFlag::head_mounted) ? display : nullptr;
    setup->set(view_properties, &view, stereo_parameters, head_mounted_display, riding, custom_field_of_view, field_of_view, zoom, &timing);
    std::uint8_t const properties = view_properties;
    view_state->set_view(view, properties);
    compute_pre_or_post_camera_called = true;
}

void update_play_view_camera(float aspect, FrameAverager* averager, PlayViews* views, engine::RenderFrameParameters* parameters,
                             engine::gui::Size const* size, engine::gui::Size const* render_size, engine::StereoViewSetup* setup,
                             engine::ViewState* view_state) {
    ASSERT(averager->compute_pre_or_post_camera_called);
    auto const frame_flags = parameters->frame_flags;
    engine::Vector4<float> secondary_tangents;
    engine::Vector4<float> tangents;
    if (has_flag(frame_flags, engine::RenderFrameFlag::stereo)) {
        auto const& first = setup->eye_frustums[0].tangents;
        auto const& second = setup->eye_frustums[1].tangents;
        secondary_tangents = {.x = pick_wider(first.x, second.x),
                              .y = pick_wider(first.y, second.y),
                              .z = pick_wider(first.z, second.z),
                              .w = pick_wider(first.w, second.w)};
        tangents = secondary_tangents;
    } else {
        auto const face = parameters->cube_face;
        auto const uses_custom_field_of_view = setup->custom_field_of_view && (face == engine::CubeFace::none || face >= engine::CubeFace::right);
        auto const field_of_view = uses_custom_field_of_view ? setup->field_of_view : settings_instance()->field_of_view_radians;
        auto const tangent = std::tan(field_of_view * 0.5f);
        auto const horizontal = tangent * aspect;
        secondary_tangents = {.x = horizontal, .y = horizontal, .z = tangent, .w = tangent};
    }
    target_view_distance = 0;
    target_view_distance_valid = false;
    auto const riding = setup->riding;
    auto const face = parameters->cube_face;
    if (face != engine::CubeFace::none) {
        if (has_flag(frame_flags, engine::RenderFrameFlag::pixel_centered)) {
            auto vertical = 1.0f;
            if (parameters->viewport.height >= MINIMUM_PIXEL_CENTERED_EXTENT) {
                vertical = pixel_centered_tangent(parameters->viewport.height);
            }
            secondary_tangents.z = vertical;
            secondary_tangents.w = vertical;
            auto horizontal = 1.0f;
            if (parameters->viewport.width >= MINIMUM_PIXEL_CENTERED_EXTENT) {
                horizontal = pixel_centered_tangent(parameters->viewport.width);
            }
            secondary_tangents.x = horizontal;
            secondary_tangents.y = horizontal;
        } else {
            secondary_tangents = {.x = 1.0f, .y = 1.0f, .z = 1.0f, .w = 1.0f};
        }
        tangents = secondary_tangents;
        engine::Matrix4x3rm<float> view;
        apply_cube_face(view, face, parameters, setup);
        auto const timing = frame_timing(parameters);
        setup->set(1, &view, nullptr, nullptr, setup->riding, false, 0.0f, setup->zoom, &timing);
        std::uint8_t const properties = 1;
        view_state->set_view(view, properties);
    } else {
        auto const* settings = settings_instance();
        if (settings->depth_of_field != 0 && settings->depth_of_field_intensity > 0 &&
            views->own_view_controller.current_type != PlayViewType::target) {
            auto const horizontal = secondary_tangents.x < secondary_tangents.y ? secondary_tangents.y : secondary_tangents.x;
            auto const vertical = secondary_tangents.z < secondary_tangents.w ? secondary_tangents.w : secondary_tangents.z;
            averager->focus_depth_of_field(setup, horizontal, vertical);
        }
        if (!has_flag(frame_flags, engine::RenderFrameFlag::stereo)) {
            widen_tangents(size, render_size, secondary_tangents, tangents);
        }
    }
    auto const near_distance = !riding ? 0.1f : 0.05f;
    view_state->level_of_detail_distance_bias = level_of_detail_offset;
    view_state->level_of_detail_distance_scale = level_of_detail_distance() * setup->zoom;
    view_state->set_perspective(tangents, secondary_tangents, near_distance, FAR_DISTANCE);
    view_state->sample_offset = parameters->sample_offset;
    auto const& viewport = parameters->viewport;
    view_state->viewport = {viewport.x, viewport.y, viewport.width, viewport.height};
}

void apply_render_frame_parameters(engine::RenderFrameParameters const& parameters, engine::gui::Rect const& rectangle, engine::ViewState& view_state) {
    constexpr std::uint8_t VIEW_PROPERTIES = 1;
    auto view = engine::Matrix4x3rm<float>::identity();
    auto const face = parameters.cube_face;
    auto field_of_view = 0.0f;
    if (face == engine::CubeFace::none) {
        field_of_view = settings()->field_of_view_radians;
    } else {
        field_of_view = engine::radians(90.0f);
        if (has_flag(parameters.frame_flags, engine::RenderFrameFlag::pixel_centered)) {
            auto const height = rectangle.height;
            auto const half_height = height / 2;
            auto const adjusted = static_cast<float>(static_cast<double>(static_cast<float>(half_height - 1)) / 0x1.fffffffffffffp-1);
            auto const angle = std::atan2(static_cast<double>(half_height), static_cast<double>(adjusted));
            field_of_view = static_cast<float>(angle + angle);
        }
        switch (face) {
        case engine::CubeFace::first_right:
            view.rotate_locally_around_y(engine::radians(90.0f));
            break;
        case engine::CubeFace::first_left:
            view.rotate_locally_around_y(-engine::radians(90.0f));
            break;
        case engine::CubeFace::first_down:
            view.rotate_locally_around_x(-engine::radians(90.0f));
            break;
        case engine::CubeFace::first_up:
            view.rotate_locally_around_x(engine::radians(90.0f));
            break;
        case engine::CubeFace::first_back:
            view.rotate_locally_around_y(engine::radians(180.0f));
            break;
        default:
            break;
        }
        if (has_flag(parameters.frame_flags, engine::RenderFrameFlag::cube_map_position)) {
            auto const& position = parameters.cube_map_position;
            view.translate_locally(-position.x, -position.y, -position.z);
        }
    }
    auto const tangent = std::tan(field_of_view * 0.5f);
    engine::Vector4<float> const tangents = {.x = tangent, .y = tangent, .z = tangent, .w = tangent};
    view_state.set_perspective(tangents, tangents, 0.1f, 2200.0f);
    view_state.sample_offset = parameters.sample_offset;
    view_state.set_view(view, VIEW_PROPERTIES);
    view_state.viewport = {rectangle.x, rectangle.y, rectangle.width, rectangle.height};
}

}
