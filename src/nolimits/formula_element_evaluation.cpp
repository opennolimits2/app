#include "nolimits/formula_element.hpp"

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/matrix.hpp"
#include "engine/spline_control_points.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/formula_element_ast.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/track_vertex.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

enum class FormulaBuiltInSymbol {
    x,
    y,
    z,
    b,
    t,
    pi,
    eg,
    vertical_roll,
};

constexpr auto MINIMUM_DISTANCE = 0x1p-22;
constexpr auto DIRECTION_THRESHOLD = 0.0015;
constexpr auto FALLBACK_DIRECTION_Z = -1.0;
constexpr std::int32_t MAXIMUM_PROBE_COUNT = 0x200;

double distance_between(FormulaSymbolTable::SampledPosition const& first, FormulaSymbolTable::SampledPosition const& second) {
    auto const delta_x = first.x - second.x;
    auto const delta_y = first.y - second.y;
    auto const delta_z = first.z - second.z;
    auto const squared_y = delta_y * delta_y;
    auto const partial = delta_x * delta_x + squared_y;
    return std::sqrt(delta_z * delta_z + partial);
}

}

void FormulaSymbolTable::reset_sample(double fraction) {
    symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::t)].value = fraction;
    symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::x)].value = 0.0;
    symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::y)].value = 0.0;
    symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::z)].value = 0.0;
    symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::b)].value = 0.0;
    symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::vertical_roll)].value = 0.0;
}

FormulaSymbolTable::SampledPosition FormulaSymbolTable::scaled_sample(FormulaElementOptions const* options) const {
    auto const x = symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::x)].value;
    auto const y = symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::y)].value;
    auto const z = symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::z)].value;
    auto const scale = options->scale;
    auto const scaled_x = x * scale;
    return {.x = options->mirror ? -scaled_x : scaled_x, .y = y * scale, .z = z * scale};
}

void RollAngle::transform(ElementTrackData const* data, engine::Matrix4x3rm<double> const* frame, double distance) {
    auto const& vertices = data->vertices;
    auto const count = vertices.size();
    if (count < 2) {
        return;
    }
    auto const* const first = vertices.data();
    std::size_t index = 0;
    if (count != 1) {
        double accumulated = 0.0;
        for (;; ++index) {
            auto const& from = first[index];
            auto const& to = first[index + 1];
            auto const delta_x = to.position.x - from.position.x;
            auto const delta_y = to.position.y - from.position.y;
            auto const delta_z = to.position.z - from.position.z;
            auto const squared_y = delta_y * delta_y;
            auto const partial = delta_x * delta_x + squared_y;
            auto const length = std::sqrt(delta_z * delta_z + partial);
            accumulated = accumulated + length;
            if (!(accumulated <= distance && index + 2 < count)) {
                break;
            }
        }
    }
    auto const& from = first[index];
    auto const& to = first[index + 1];
    auto const delta_x = to.position.x - from.position.x;
    auto const delta_y = to.position.y - from.position.y;
    auto const delta_z = to.position.z - from.position.z;
    auto const squared_y = delta_y * delta_y;
    auto const partial = delta_x * delta_x + squared_y;
    auto const length = std::sqrt(delta_z * delta_z + partial);
    engine::Vector3<double> direction = {.x = 0.0, .y = 0.0, .z = 0.0};
    if (!(length < engine::negligible_magnitude<double>)) {
        auto const inverse = 1.0 / length;
        direction = {.x = delta_x * inverse, .y = delta_y * inverse, .z = delta_z * inverse};
    }
    engine::Matrix4x3rm<double> local_frame;
    if (vertical) {
        vertical_frame_from_direction(direction, local_frame, angle);
    } else {
        horizontal_frame_from_direction(direction, local_frame, angle);
    }
    auto const combined = *frame * local_frame;
    *this = nolimits::roll_angle(combined, VerticalTolerance::degrees_45);
}

bool FormulaElement::sample_direction(FormulaElementOptions const* options, engine::Vector3<double>* forward, engine::Vector3<double>* backward,
                                        double step) {
    auto& table = symbol_table;
    table.reset_sample(0.0);
    execute_formula_object(ast.statements, &table);
    auto const origin = table.scaled_sample(options);
    auto length = 0.0;
    engine::Vector3<double> forward_delta;
    for (std::int32_t probe = 1;; ++probe) {
        auto const scaled = static_cast<double>(probe) * 0x1p-9;
        table.reset_sample(scaled * step);
        execute_formula_object(ast.statements, &table);
        auto const sample = table.scaled_sample(options);
        length = distance_between(sample, origin);
        forward_delta = {.x = sample.x - origin.x, .y = sample.y - origin.y, .z = sample.z - origin.z};
        if (length < engine::negligible_magnitude<double>) {
            if (probe == MAXIMUM_PROBE_COUNT) {
                break;
            }
            continue;
        }
        if (length >= DIRECTION_THRESHOLD || probe == MAXIMUM_PROBE_COUNT) {
            break;
        }
    }
    auto const forward_valid = !(length < MINIMUM_DISTANCE);
    *forward = forward_valid ? forward_delta * (1.0 / length) : engine::Vector3<double>{.x = 0.0, .y = 0.0, .z = FALLBACK_DIRECTION_Z};
    table.reset_sample(1.0);
    execute_formula_object(ast.statements, &table);
    auto const end = table.scaled_sample(options);
    double backward_length = 0.0;
    engine::Vector3<double> backward_delta;
    for (std::int32_t probe = 1;; ++probe) {
        auto const scaled = static_cast<double>(probe) * -0x1p-9;
        table.reset_sample(scaled * step + 1.0);
        execute_formula_object(ast.statements, &table);
        auto const sample = table.scaled_sample(options);
        backward_length = distance_between(end, sample);
        backward_delta = {.x = end.x - sample.x, .y = end.y - sample.y, .z = end.z - sample.z};
        if (backward_length < engine::negligible_magnitude<double>) {
            if (probe == MAXIMUM_PROBE_COUNT) {
                break;
            }
            continue;
        }
        if (backward_length >= DIRECTION_THRESHOLD || probe == MAXIMUM_PROBE_COUNT) {
            break;
        }
    }
    if (backward_length < MINIMUM_DISTANCE) {
        *backward = {.x = 0.0, .y = 0.0, .z = FALLBACK_DIRECTION_Z};
        return false;
    }
    *backward = backward_delta * (1.0 / backward_length);
    return forward_valid;
}

bool FormulaElement::evaluate_vertices(NLCoaster* coaster, CustomTrack* attach_track, std::int32_t vertex_count,
                                         FormulaElementOptions const* options, std::string* error, ElementTrackData* data) {
    if (ast.statements == nullptr) {
        error->assign("Not compiled successfully");
        return false;
    }
    auto const interior_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(vertex_count) - 3u);
    if (!(interior_count > 0)) {
        error->assign("Vertex Count too small");
        return false;
    }
    if (!(roll_point_count > 1)) {
        error->assign("Rollpoint Count too small");
        return false;
    }
    std::vector<engine::Vector3<double>> points;
    data->roll_points.clear();
    data->vertices.clear();
    for (auto& symbol : symbol_table.symbols) {
        if (!symbol.built_in && symbol.type == FormulaSymbolType::question) {
            continue;
        }
        symbol.value = 0.0;
    }
    auto const roll_count = std::max(roll_point_count, 2);
    engine::Vector3<double> forward = {};
    engine::Vector3<double> backward = {};
    auto const interior = static_cast<double>(interior_count);
    auto const step = 0.3 / interior;
    auto const direction_valid = sample_direction(options, &forward, &backward, step);
    auto const last_roll_index = roll_count - 1;
    if (last_roll_index >= 0) {
        auto const last_roll = static_cast<double>(last_roll_index);
        for (std::int32_t index = 0; index != roll_count; ++index) {
            auto fraction = 0.0;
            if (index != 0) {
                fraction = 1.0;
                if (index != last_roll_index) {
                    fraction = static_cast<double>(index) / last_roll;
                }
            }
            symbol_table.reset_sample(fraction);
            execute_formula_object(ast.statements, &symbol_table);
            auto* const symbols = symbol_table.symbols.data();
            auto const roll = symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::b)].value;
            auto const strict = symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::vertical_roll)].value != 0.0;
            auto const applied_roll = options->mirror ? -roll : roll;
            ElementRollPoint roll_point;
            roll_point.fraction = fraction;
            roll_point.accumulated_roll = 0.0;
            roll_point.reference_roll.angle = applied_roll;
            roll_point.reference_roll.vertical = strict;
            roll_point.strict = false;
            data->roll_points.push_back(roll_point);
        }
    }
    if (vertex_count >= 3) {
        engine::Vector3<double> previous = {};
        for (std::int32_t index = 0;; ++index) {
            auto fraction = 0.0;
            if (index != 0) {
                fraction = 1.0;
                if (index != interior_count) {
                    fraction = static_cast<double>(index) / interior;
                }
            }
            symbol_table.reset_sample(fraction);
            execute_formula_object(ast.statements, &symbol_table);
            auto* const symbols = symbol_table.symbols.data();
            auto const scale = options->scale;
            engine::Vector3<double> position = {.x = symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::x)].value * scale,
                                              .y = symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::y)].value * scale,
                                              .z = symbols[static_cast<std::size_t>(FormulaBuiltInSymbol::z)].value * scale};
            if (options->mirror) {
                position.x = -position.x;
            }
            clamp_to_park_bounds<double>(position);
            auto accepted = true;
            if (index != 0) {
                auto const delta_x = position.x - previous.x;
                auto const delta_y = position.y - previous.y;
                auto const delta_z = position.z - previous.z;
                auto const squared_y = delta_y * delta_y;
                auto const partial = delta_x * delta_x + squared_y;
                auto const distance = std::sqrt(delta_z * delta_z + partial);
                accepted = distance > MINIMUM_DISTANCE;
            }
            if (accepted) {
                points.push_back(position);
                previous = position;
            }
            if (index == interior_count) {
                break;
            }
        }
    }
    if (!symbol_table.error_text.empty()) {
        error->assign("Formula: ");
        error->append(symbol_table.error_text.data(), symbol_table.error_text.size());
        return false;
    }
    if (!direction_valid || !(points.size() > 1)) {
        error->assign("Invalid formula! Could not create enough points, because some points did overlap.");
        return false;
    }
    std::vector<engine::Vector3<double>> control_points;
    engine::Tools::build_chord_length_control_points(&points, &forward, &backward, &control_points);
    if (options->reverse) {
        std::swap(forward, backward);
        std::reverse(control_points.begin(), control_points.end());
        std::reverse(data->roll_points.begin(), data->roll_points.end());
        for (auto& roll_point : data->roll_points) {
            roll_point.fraction = 1.0 - roll_point.fraction;
            roll_point.reference_roll.angle = -roll_point.reference_roll.angle;
        }
    }
    std::vector<engine::Vector3<float>> float_points;
    auto const control_count = control_points.size();
    data->vertices.reserve(control_count);
    auto const added_count = std::max<std::size_t>(control_count, 1);
    if (!control_points.empty()) {
        for (std::size_t index = 0; index < added_count; ++index) {
            auto const& control = control_points[index];
            float_points.push_back({.x = static_cast<float>(control.x), .y = static_cast<float>(control.y), .z = static_cast<float>(control.z)});
            append_element_vertex(data->vertices, control.x, control.y, control.z, 1.0, false);
        }
    }
    auto frame = engine::Matrix4x3rm<double>::identity();
    auto ground_frame = engine::Matrix4x3rm<double>::identity();
    double base_x = 0.0;
    double base_y = 0.0;
    double base_z = 0.0;
    if (attach_track != nullptr) {
        auto const track_vertex_count = static_cast<std::uint32_t>(attach_track->vertices.size());
        if (track_vertex_count != 0) {
            auto const last_index = static_cast<std::int32_t>(track_vertex_count - 1);
            auto const coord = attach_track->step_coord_from_vertex_span_position(static_cast<double>(last_index));
            attach_track->matrix_at(TrackTrace::heartline, coord, true, frame);
            frame.rows[0][3] = 0.0;
            frame.rows[1][3] = 0.0;
            frame.rows[2][3] = 0.0;
            if (!options->full_orientation) {
                frame.set_rotation_around_y(std::atan2(frame.rows[0][2], frame.rows[2][2]));
            }
            auto const* const last_vertex = attach_track->vertex(last_index);
            base_x = last_vertex->position.x;
            base_y = last_vertex->position.y;
            base_z = last_vertex->position.z;
        }
    } else {
        base_x = 0.0;
        base_y = coaster->style->above_terrain_vertex_height;
        base_z = 0.0;
        if (float_points.size() >= 2 && !data->vertices.empty()) {
            auto* elements = float_points.data();
            engine::GraphTools::VectorGetVertexPosAt<engine::Vector3<float>*> source(&elements);
            engine::AxisAlignedBoundingBox box;
            box.set_from_points(float_points.size(), &source);
            auto const lowest_y = box.center.y - box.half_extents.y;
            auto const shifted_z = 0.0 - static_cast<double>(box.center.z);
            auto const shifted_x = base_x - static_cast<double>(box.center.x);
            auto const shifted_y = base_y - static_cast<double>(lowest_y);
            auto const* const first = data->vertices.data();
            base_x = shifted_x + first->position.x;
            base_y = shifted_y + first->position.y;
            base_z = shifted_z + first->position.z;
        }
    }
    if (control_count >= 2) {
        auto const* const vertices = data->vertices.data();
        auto const delta_x = vertices[1].position.x - vertices[0].position.x;
        auto const delta_z = vertices[1].position.z - vertices[0].position.z;
        ground_frame.set_rotation_around_y(std::atan2(-delta_x, -delta_z));
    }
    auto transposed = ground_frame;
    transposed.transpose_rotation();
    transposed.rows[0][3] = 0.0;
    transposed.rows[1][3] = 0.0;
    transposed.rows[2][3] = 0.0;
    auto placement = frame * transposed;
    if (!control_points.empty()) {
        auto const* const first = data->vertices.data();
        placement.translate_locally(-first->position.x, -first->position.y, -first->position.z);
    }
    auto length = 0.0;
    auto* vertex = data->vertices.data();
    auto* const vertex_end = vertex + data->vertices.size();
    if (vertex != vertex_end && vertex + 1 != vertex_end) {
        for (auto* next = vertex + 1; next != vertex_end; ++next, ++vertex) {
            auto const delta_x = next->position.x - vertex->position.x;
            auto const delta_y = next->position.y - vertex->position.y;
            auto const delta_z = next->position.z - vertex->position.z;
            auto const squared_y = delta_y * delta_y;
            auto const partial = delta_x * delta_x + squared_y;
            length = length + std::sqrt(delta_z * delta_z + partial);
        }
    }
    for (auto& roll_point : data->roll_points) {
        roll_point.reference_roll.transform(data, &placement, length * roll_point.fraction);
    }
    for (auto& each : data->vertices) {
        auto const transformed = placement.transform_point({.x = each.position.x, .y = each.position.y, .z = each.position.z});
        each.position.x = base_x + transformed.x;
        each.position.y = base_y + transformed.y;
        each.position.z = base_z + transformed.z;
    }
    return true;
}

}
