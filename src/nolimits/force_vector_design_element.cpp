#include "nolimits/force_vector_design_element.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/spline.hpp"
#include "engine/text_format.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/command.hpp"
#include "nolimits/command_receiver.hpp"
#include "nolimits/commands/remember_and_reset_force_vector_design_setting_command.hpp"
#include "nolimits/config.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_event.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/force_spline.hpp"
#include "nolimits/main.hpp"
#include "engine/numeric_locale_scope.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/track_tools.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {
namespace {
using engine::Spline::KeyValue;
using Points = std::vector<KeyValue>;

constexpr auto SLOPE_DIVISOR = 1.2;

struct KeyLess {
    bool operator()(KeyValue const& left, KeyValue const& right) const {
        return left.key < right.key;
    }
};
}

ForceVectorDesignElement::ForceVectorDesignElement() {
    settings.reset();
    reference_acceleration = config::gravity;
    start_speed = 250.0 / 9.0;
    total_time = 8.0;
    initial_vertical_acceleration = config::gravity;
    initial_lateral_acceleration = 0.0;
    initial_absolute_roll = 0.0;
    initial_relative_roll = 0.0;
    reset_samples();
    focus_limit_time = -1.0;
}

ForceVectorDesignElement::~ForceVectorDesignElement() = default;

void ForceVectorDesignElement::begin_edit(Editor* editor) {
    if (editing != 0) {
        engine::Tools::intern_error("element already init'd");
    }
    if (editor == nullptr) {
        previous_tool_mode = EditorToolMode::select_modify;
    } else {
        if (auto* const park = editor->park.get()) {
            previous_recording = park->recording;
            park->recording = 1;
        }
        previous_tool_mode = editor->tool_mode;
        if (previous_tool_mode != EditorToolMode::element_editing) {
            editor->set_tool_mode(EditorToolMode::element_editing);
        }
    }
    editing = 1;
    set_initial_accelerations(initial_vertical_acceleration, initial_lateral_acceleration, initial_absolute_roll);
}

void ForceVectorDesignElement::set_initial_accelerations(double vertical, double lateral, double roll) {
    initial_vertical_acceleration = vertical;
    if (vertical_points.front().value != vertical) {
        vertical_points.front().value = vertical;
        splines[0].rebuild(vertical_points);
    }
    initial_lateral_acceleration = lateral;
    if (lateral_points.front().value != lateral) {
        lateral_points.front().value = lateral;
        splines[1].rebuild(lateral_points);
    }
    initial_absolute_roll = roll;
    auto const initial_roll = settings.absolute_roll ? initial_absolute_roll : initial_relative_roll;
    if (roll_points.front().value != initial_roll) {
        roll_points.front().value = initial_roll;
        splines[2].rebuild(roll_points);
    }
}

void ForceVectorDesignElement::end_edit(Editor* editor) {
    initial_vertical_acceleration = vertical_points.front().value;
    initial_lateral_acceleration = lateral_points.front().value;
    auto const roll = roll_points.front().value;
    if (settings.absolute_roll) {
        initial_absolute_roll = roll;
    } else {
        initial_relative_roll = roll;
    }
    if (editing == 0) {
        engine::Tools::intern_error("element not init'd");
    }
    undo_held_command(editor);
    if (editor != nullptr) {
        if (auto* const park = editor->park.get()) {
            park->recording = previous_recording;
        }
        editor->set_tool_mode(previous_tool_mode);
    }
    editing = 0;
}

bool ForceVectorDesignElement::read_initial_accelerations(double* first, double* second, double* vertical, double* lateral, double* roll) {
    if (first != nullptr) {
        *first = 0.0;
    }
    if (second != nullptr) {
        *second = 0.0;
    }
    if (vertical != nullptr) {
        *vertical = 0.0;
    }
    if (lateral != nullptr) {
        *lateral = 0.0;
    }
    if (roll != nullptr) {
        *roll = 0.0;
    }
    auto* const editor = editor_instance.get();
    auto* const park = Park::instance();
    if (editor == nullptr || park == nullptr) {
        return false;
    }
    auto coaster = editor->retain_coaster();
    if (coaster.get() == nullptr) {
        return false;
    }
    auto* const track = coaster->selected_standard_track_end_vertex();
    if (track == nullptr) {
        return false;
    }
    if (static_cast<std::uint32_t>(track->vertices.size()) == 1) {
        if (vertical != nullptr) {
            *vertical = reference_acceleration;
        }
        return true;
    }
    auto const heartline = coaster->heartline_offset(coaster->style.get());
    auto const length = track->trace_length(TrackTrace::heartline);
    if (!(length >= 1.2)) {
        return true;
    }
    engine::Matrix4x3rm<double> end_frame;
    engine::Matrix4x3rm<double> previous_frame;
    track->matrix_at(TrackTrace::heartline, track->step_coord_from_distance(TrackTrace::heartline, length, nullptr, nullptr), true,
                  end_frame);
    if (roll != nullptr) {
        *roll = horizontal_roll_angle(end_frame);
    }
    track->matrix_at(TrackTrace::heartline,
                  track->step_coord_from_distance(TrackTrace::heartline, length - 1.2, nullptr, nullptr), true,
                  previous_frame);
    previous_frame.invert_rigid();
    engine::Vector3<double> const direction = {.x = -end_frame.rows[0][2], .y = -end_frame.rows[1][2], .z = -end_frame.rows[2][2]};
    auto const local = previous_frame.rotate_vector(direction);
    auto const pitch = std::atan2(local.y, -local.z);
    auto const yaw = std::atan2(-local.x, -local.z);
    auto const pitch_slope = std::tan(pitch) / SLOPE_DIVISOR;
    auto const yaw_slope = std::tan(yaw) / SLOPE_DIVISOR;
    if (first != nullptr) {
        *first = pitch_slope;
    }
    if (second != nullptr) {
        *second = yaw_slope;
    }
    auto const lateral_base = end_frame.rows[1][0];
    auto vertical_result = end_frame.rows[1][1] * reference_acceleration;
    auto const negative_reference = -reference_acceleration;
    if (std::fabs(pitch_slope) > engine::Spline::small_magnitude_bound) {
        auto const sum = heartline.y + 1.0 / pitch_slope;
        if (std::fabs(sum) > engine::Spline::small_magnitude_bound) {
            auto ratio = start_speed / sum / pitch_slope;
            ratio = ratio * ratio;
            vertical_result = pitch_slope * ratio + vertical_result;
        }
    }
    auto lateral_result = lateral_base * negative_reference;
    if (std::fabs(yaw_slope) > engine::Spline::small_magnitude_bound) {
        auto const sum = heartline.x + 1.0 / yaw_slope;
        if (std::fabs(sum) > engine::Spline::small_magnitude_bound) {
            auto ratio = start_speed / sum / yaw_slope;
            ratio = ratio * ratio;
            lateral_result = yaw_slope * ratio + lateral_result;
        }
    }
    if (vertical != nullptr) {
        *vertical = vertical_result;
    }
    if (lateral != nullptr) {
        *lateral = lateral_result;
    }
    return true;
}

void ForceVectorDesignElement::reset_curve(Points& points, double const& total_time, double value) {
    if (points.empty()) {
        points.emplace_back(KeyValue{.key = 0.0, .value = value});
    }
    points.front().key = 0.0;
    if (points.size() == 1) {
        points.emplace_back(KeyValue{.key = total_time, .value = value});
    }
    points[1].key = total_time;
}

void ForceVectorDesignElement::reset_samples() {
    reset_curve(vertical_points, total_time, config::gravity);
    reset_curve(lateral_points, total_time, 0.0);
    reset_curve(roll_points, total_time, 0.0);
}

void ForceSpline::rebuild(Points const& points) {
    knots.clear();
    polynomials.clear();
    interval_count = 0;
    std::vector<double> values;
    if (points.size() < 2) {
        return;
    }
    for (auto const& point : points) {
        auto const count = values.size();
        auto placed = false;
        for (std::size_t index = 0; index != count; ++index) {
            auto const knot = knots[index];
            if (!(std::fabs(point.key - knot) > engine::Spline::small_magnitude_bound)) {
                placed = true;
                break;
            }
            if (point.key < knot) {
                knots.insert(knots.begin() + static_cast<std::ptrdiff_t>(index), point.key);
                values.insert(values.begin() + static_cast<std::ptrdiff_t>(index), point.value);
                placed = true;
                break;
            }
        }
        if (placed) {
            continue;
        }
        knots.push_back(point.key);
        values.push_back(point.value);
    }
    auto const value_count = values.size();
    if (value_count <= 1) {
        polynomials.clear();
        return;
    }
    interval_count = value_count - 1;
    polynomials.resize(interval_count);
    engine::Spline::build_interpolating_spline(interval_count, knots.data(), values.data(), 1, 1, polynomials.data(), 0.0, 0.0);
}

double ForceSpline::evaluate_catmull_rom(Points const& points, double time) {
    if (points.empty()) {
        return 0.0;
    }
    auto const count = points.size();
    auto sorted = points;
    std::sort(sorted.begin(), sorted.end(), KeyLess{});
    ASSERT(count < std::size_t(INT32_MAX));
    return engine::Spline::interpolate_catmull_rom_pairs(static_cast<std::int32_t>(count), sorted.data(), time);
}

namespace {
constexpr std::size_t MINIMUM_FRAME_COUNT = 10;

constexpr std::int32_t NO_LIMIT_FRAME = -1;
}

bool ForceVectorDesignElement::integrate_design(bool refresh_start, std::string* message, double* end_speed,
                                                  ForceVectorDesignerDialog* dialog) {
    auto* const editor = editor_instance.get();
    if (editor == nullptr) {
        message->assign("Not in Editor");
        return false;
    }
    if (editor->park == nullptr) {
        message->assign("No Park loaded");
        return false;
    }
    auto coaster = editor->retain_coaster();
    if (coaster.get() == nullptr) {
        message->assign("No current coaster");
        return false;
    }
    if (coaster->frozen) {
        message->assign("Coaster is frozen");
        return false;
    }
    undo_held_command(editor);
    auto const heartline = coaster->heartline_offset(coaster->style.get());
    auto* const attach_track = coaster->selected_standard_track_end_vertex();
    engine::Matrix4x3rm<double> attach_frame;
    track_attach_frame(attach_track, attach_frame);
    auto* const friction_model = coaster->friction_model.get();
    auto speed = start_speed;
    double vertical_slope = 0.0;
    double lateral_slope = 0.0;
    read_initial_accelerations(&vertical_slope, &lateral_slope, nullptr, nullptr, nullptr);
    auto const sample_interval = 1.0 / static_cast<double>(settings.sampling_frequency);
    auto const rounded_sample_count = static_cast<std::int32_t>(std::ceil(total_time / sample_interval));
    auto const sample_count = rounded_sample_count != 0 ? rounded_sample_count : 1;
    speed_samples.clear();
    frames.clear();
    auto current = attach_frame;
    frames.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(sample_count) + 1u))));
    frames.emplace_back(ElementFrame{.frame = current, .segment_length = 0.0, .roll = 0.0});
    speed_samples.emplace_back(KeyValue{.key = 0.0, .value = speed});
    std::int32_t limit_frame_index = NO_LIMIT_FRAME;
    auto vertical_stalled = false;
    auto lateral_stalled = false;
    auto track_stalled = false;
    auto valid = true;
    auto time = 0.0;
    if (sample_count >= 1) {
        auto const step_time = total_time / static_cast<double>(sample_count);
        for (std::int32_t index = 1;; ++index) {
            auto const sample_time = index == sample_count ? total_time : step_time * static_cast<double>(index);
            auto const pitch = std::atan2(-current.rows[1][2], std::sqrt(current.rows[0][2] * current.rows[0][2] + current.rows[2][2] * current.rows[2][2]));
            auto const sine = std::sin(pitch);
            auto vertical_g = current.rows[1][1] * reference_acceleration;
            auto const speed_squared = speed * speed;
            auto vertical_term = speed_squared;
            if (std::fabs(vertical_slope) > engine::Spline::small_magnitude_bound) {
                auto const sum = heartline.y + 1.0 / vertical_slope;
                if (std::fabs(sum) > engine::Spline::small_magnitude_bound) {
                    auto const ratio = speed / sum / vertical_slope;
                    vertical_term = ratio * ratio;
                    vertical_g = vertical_slope * vertical_term + vertical_g;
                }
            }
            auto const negative_reference = -reference_acceleration;
            auto lateral_g = current.rows[1][0] * negative_reference;
            auto lateral_term = speed_squared;
            if (std::fabs(lateral_slope) > engine::Spline::small_magnitude_bound) {
                auto const sum = heartline.x + 1.0 / lateral_slope;
                if (std::fabs(sum) > engine::Spline::small_magnitude_bound) {
                    auto const ratio = speed / sum / lateral_slope;
                    lateral_term = ratio * ratio;
                    lateral_g = lateral_slope * lateral_term + lateral_g;
                }
            }
            auto const target_vertical = splines[0].evaluate(vertical_points, settings.vertical_spline_type, sample_time);
            time = sample_time;
            auto const target_lateral = splines[1].evaluate(lateral_points, settings.horizontal_spline_type, sample_time);
            auto const step_length = step_time * speed;
            auto pitch_step = 0.0;
            auto yaw_step = 0.0;
            if (std::fabs(vertical_slope) > engine::Spline::small_magnitude_bound) {
                auto const sum = heartline.y + 1.0 / vertical_slope;
                auto const quotient = step_length / sum;
                pitch_step = std::fabs(sum) > engine::Spline::small_magnitude_bound ? quotient : 0.0;
            }
            if (std::fabs(lateral_slope) > engine::Spline::small_magnitude_bound) {
                auto const sum = heartline.x + 1.0 / lateral_slope;
                auto const quotient = step_length / sum;
                yaw_step = std::fabs(sum) > engine::Spline::small_magnitude_bound ? quotient : 0.0;
            }
            current.translate_locally(-heartline.x, -heartline.y, -0.0);
            auto const half_step = step_length * -0.5;
            current.translate_locally(0.0, 0.0, half_step);
            if (pitch_step != 0.0) {
                current.rotate_locally_around_x(pitch_step);
            }
            if (yaw_step != 0.0) {
                current.rotate_locally_around_y(yaw_step);
            }
            current.translate_locally(0.0, 0.0, half_step);
            current.translate_locally(heartline.x, heartline.y, 0.0);
            if (settings.absolute_roll) {
                auto const current_roll = horizontal_roll_angle(current);
                auto const target_roll = splines[2].evaluate(roll_points, settings.roll_spline_type, time);
                auto const correction = engine::radians_difference(target_roll, current_roll);
                if (correction != 0.0) {
                    current.rotate_locally_around_z(correction);
                }
            } else {
                auto const roll_rate = splines[2].evaluate(roll_points, settings.roll_spline_type, time);
                auto const rotation = step_time * roll_rate;
                if (rotation != 0.0) {
                    current.rotate_locally_around_z(rotation);
                }
            }
            frames.emplace_back(ElementFrame{.frame = current, .segment_length = 0.0, .roll = 0.0});
            auto const vertical_ok = vertical_term > engine::Spline::small_magnitude_bound;
            if (vertical_ok) {
                vertical_slope = (target_vertical - vertical_g) / vertical_term + vertical_slope;
            } else {
                vertical_stalled = true;
            }
            auto const lateral_ok = lateral_term > engine::Spline::small_magnitude_bound;
            if (lateral_ok) {
                lateral_slope = (target_lateral - lateral_g) / lateral_term + lateral_slope;
            } else {
                lateral_stalled = true;
            }
            if (!settings.constant_speed) {
                auto const slope_acceleration = sine * negative_reference;
                auto const speed_change = step_time * slope_acceleration;
                auto const accelerated = speed + speed_change;
                auto const friction = step_time * friction_model->deceleration(accelerated);
                if (accelerated >= 0.0) {
                    speed = 0.0;
                    if (accelerated > friction) {
                        speed = accelerated - friction;
                    }
                } else {
                    speed = 0.0;
                    if (!(accelerated >= -friction)) {
                        speed = accelerated + friction;
                    }
                }
            }
            auto const stalled = speed < settings.stall_speed;
            speed = stalled ? 0.0 : speed;
            track_stalled = stalled ? true : track_stalled;
            speed_samples.emplace_back(KeyValue{.key = time, .value = speed});
            if (focus_limit_time >= 0.0 && limit_frame_index == NO_LIMIT_FRAME) {
                if (!(time >= focus_limit_time)) {
                    limit_frame_index = NO_LIMIT_FRAME;
                } else {
                    auto const frame_total = frames.size();
                    ASSERT(frame_total < std::size_t(INT32_MAX - 1));
                    limit_frame_index = static_cast<std::int32_t>(frame_total - 1);
                }
            }
            valid = !stalled && vertical_ok && lateral_ok;
            if (!(index < sample_count && valid)) {
                break;
            }
        }
    }
    track_data.vertices.clear();
    track_data.roll_points.clear();
    for (std::size_t frame_position = 0; frame_position != frames.size(); ++frame_position) {
        auto const& frame = frames[frame_position];
        engine::Vector3<double> const position = {.x = frame.frame.rows[0][3], .y = frame.frame.rows[1][3], .z = frame.frame.rows[2][3]};
        auto inside = position;
        clamp_to_park_bounds(inside);
        if (inside.x != position.x || inside.y != position.y || inside.z != position.z) {
            frames.resize(frame_position);
            message->assign("Out of space limits");
            valid = false;
            break;
        }
    }
    if (frames.size() < MINIMUM_FRAME_COUNT) {
        message->assign("Too short");
        valid = false;
        coaster.reset();
    } else {
        auto const has_limit = limit_frame_index != NO_LIMIT_FRAME;
        auto const spacing = nolimits::settings()->force_vector_minimum_vertex_distance;
        auto const total_length = build_element_track_data(frames, track_data.vertices, track_data.roll_points, spacing);
        auto trigger_fraction = 0.0;
        if (has_limit) {
            auto const frame_total = frames.size();
            ASSERT(frame_total < std::size_t(INT32_MAX));
            auto const last_index = static_cast<std::size_t>(static_cast<std::uint32_t>(limit_frame_index));
            auto const summed_last = frame_total - 1 < last_index ? frame_total - 1 : last_index;
            auto sum = 0.0;
            if (!frames.empty()) {
                for (std::size_t frame_index = 0; frame_index <= summed_last; ++frame_index) {
                    sum += frames[frame_index].segment_length;
                }
            }
            auto const fraction = sum / total_length;
            trigger_fraction = total_length >= engine::Spline::small_magnitude_bound ? fraction : 0.0;
        }
        if (attach_track == nullptr) {
            coaster->recenter_element_data(track_data);
        }
        auto const keeps_selection = !valid || refresh_start;
        *end_speed = speed;
        engine::IntrusivePointer<NLCommand> remembered;
        auto adds_trigger_point = has_limit;
        if (!keeps_selection) {
            adds_trigger_point = false;
            if (dialog != nullptr) {
                remembered = engine::IntrusivePointer<NLCommand>{new RememberAndResetForceVectorDesignSettingCommand(dialog)};
            }
        }
        add_track(editor, coaster.get(), attach_track, keeps_selection, &track_data, trigger_fraction, remembered.get(),
                          adds_trigger_point);
        remembered.reset();
        coaster.reset();
        if (valid) {
            message->assign("OK");
            return true;
        }
    }
    if (vertical_stalled) {
        engine::NumericLocaleScope const scope;
        engine::format_text(*message, "V Spline-Stall at %.2f sec", time);
        return false;
    }
    if (lateral_stalled) {
        engine::NumericLocaleScope const scope;
        engine::format_text(*message, "H Spline-Stall at %.2f sec", time);
        return false;
    }
    if (track_stalled) {
        engine::NumericLocaleScope const scope;
        engine::format_text(*message, "Track-Stall at %.2f sec", time);
    }
    return false;
}
}
