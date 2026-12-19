#include "nolimits/coaster_comb_spline_box_generator.hpp"

#include "engine/waveform.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_spline_data_converter.hpp"
#include "nolimits/comb_spline.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/track.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
constexpr auto BOX_EPSILON = 0x1p-22f;

constexpr auto NEGATIVE_BOX_EPSILON = -0x1p-22f;

constexpr std::int32_t MAXIMUM_BOX_COUNT = 0x4c;
}

CoasterCombSplineBoxGenerator::CoasterCombSplineBoxGenerator(std::vector<engine::Vector2<float>>* points, EditObject* edit_object,
                                                                 CoasterSplineDataConverter* converter, engine::Vector2<float> tooth_size,
                                                                 engine::Vector2<float> scale, bool mirrored)
    : points(points), edit_object(edit_object), converter(converter), tooth_size(tooth_size), scale(scale), mirrored(mirrored) {}

void CoasterCombSplineBoxGenerator::consume(TrackSampleValues const* values, engine::Matrix4x3rm<double> const* frame) {
    auto const first_count = points->size();
    auto const tooth = converter->convert(values);
    auto const tooth_first = static_cast<float>(tooth.first);
    auto const tooth_second = static_cast<float>(tooth.second);
    points->emplace_back(engine::Vector2<float>{.x = tooth_first, .y = tooth_second});
    edit_object->pick.distance = static_cast<double>(first_count);
    auto const scaled_x = scale.x * tooth_first;
    auto const scaled_y = scale.y * tooth_second;
    engine::Matrix4x3rm<float> matrix;
    engine::convert(*frame, matrix);
    std::int32_t added_boxes;
    if (mirrored != 0) {
        auto const length = std::sqrt(scaled_x * scaled_x + scaled_y * scaled_y);
        if (!(length >= BOX_EPSILON)) {
            return;
        }
        matrix.rotate_locally_around_z(-std::atan2(scaled_x, scaled_y));
        auto const extent = length + tooth_size.x;
        edit_object->add_box_faces(&matrix, tooth.colors[1], true, true, false, true, tooth_size.y, extent, tooth_size.y, 0.0f, extent * 0.5f,
                                   0.0f);
        added_boxes = 1;
    } else {
        bool skipped_horizontal = false;
        added_boxes = 1;
        if (scaled_x >= BOX_EPSILON) {
            auto const extent = scaled_x + tooth_size.x;
            edit_object->add_box_faces(&matrix, tooth.colors[0], true, true, true, false, extent, tooth_size.y, tooth_size.y, extent * 0.5f, 0.0f,
                                       tooth_size.y * -0.5f);
            added_boxes = 2;
        } else if (scaled_x <= NEGATIVE_BOX_EPSILON) {
            auto const extent = tooth_size.x - scaled_x;
            edit_object->add_box_faces(&matrix, tooth.colors[0], true, false, true, true, extent, tooth_size.y, tooth_size.y, extent * -0.5f, 0.0f,
                                       tooth_size.y * -0.5f);
            added_boxes = 2;
        } else {
            skipped_horizontal = true;
        }
        if (scaled_y >= BOX_EPSILON) {
            auto const extent = scaled_y + tooth_size.x;
            edit_object->add_box_faces(&matrix, tooth.colors[1], true, true, false, true, tooth_size.y, extent, tooth_size.y, 0.0f, extent * 0.5f,
                                       tooth_size.y * -0.5f);
        } else if (scaled_y <= NEGATIVE_BOX_EPSILON) {
            auto const extent = tooth_size.x - scaled_y;
            edit_object->add_box_faces(&matrix, tooth.colors[1], false, true, true, true, tooth_size.y, extent, tooth_size.y, 0.0f, extent * -0.5f,
                                       tooth_size.y * -0.5f);
        } else {
            if (skipped_horizontal) {
                return;
            }
            added_boxes = 1;
        }
    }
    box_count += added_boxes;
    if (box_count >= MAXIMUM_BOX_COUNT) {
        edit_object->current_draw_object = nullptr;
        edit_object->new_draw_object_pending = true;
        box_count = 0;
    }
}
}
