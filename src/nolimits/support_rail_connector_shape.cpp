#include "nolimits/support_rail_connector_shape.hpp"

#include "engine/file_path.hpp"
#include "nolimits/final_render_create_rasc_input.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/rail_connector_clamp.hpp"
#include "nolimits/track_segment_build.hpp"

namespace nolimits {
void RecomputeShapeSizeFlagMatrix::recompute_shape_dive_clamp(engine::JobState* context, FinalRenderCreateRascInput* input, char const* first_dive,
                                                              char const* second_dive, char const* third_dive, char const* first_plain,
                                                              char const* second_plain, char const* third_plain) const {
    constexpr auto FIRST_LIMIT = 0.5334;
    constexpr auto SECOND_LIMIT = 0.9144;
    engine::FilePath path;
    auto const dive = dive_style;
    double divisor = 1.0668;
    if (size < FIRST_LIMIT) {
        divisor = 0.508;
    } else if (size < SECOND_LIMIT) {
        divisor = 0.762;
    }
    auto const scaled = size / divisor;
    if (size < FIRST_LIMIT) {
        auto text = dive ? engine::FilePath(first_dive) : engine::FilePath(first_plain);
        path.assign_moved(text);
    } else if (size < SECOND_LIMIT) {
        auto text = dive ? engine::FilePath(second_dive) : engine::FilePath(second_plain);
        path.assign_moved(text);
    } else {
        auto text = dive ? engine::FilePath(third_dive) : engine::FilePath(third_plain);
        path.assign_moved(text);
    }
    input->build_rail_connector_clamp(context, &matrix, &path, static_cast<float>(scaled), band_m_style, tube_spine);
}
}
