#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster_spline_data_converter.hpp"
#include "nolimits/track_sample_consumer.hpp"
#include "nolimits/track_sample_visitors.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
struct CoasterCombSplineBoxGenerator : TrackSampleConsumer {
    CoasterCombSplineBoxGenerator(std::vector<engine::Vector2<float>>* points, EditObject* edit_object, CoasterSplineDataConverter* converter,
                                    engine::Vector2<float> tooth_size, engine::Vector2<float> scale, bool mirrored);

    std::vector<engine::Vector2<float>>* points = nullptr;
    EditObject* edit_object = nullptr;
    CoasterSplineDataConverter* converter = nullptr;
    engine::Vector2<float> tooth_size;
    engine::Vector2<float> scale;
    bool mirrored = false;
    std::int32_t box_count = 0;

    void consume(TrackSampleValues const* values, engine::Matrix4x3rm<double> const* frame) override;
};
}
