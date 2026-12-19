#include "nolimits/commands/weight_slider_command.hpp"

#include "engine/job_state.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_vertex.hpp"

#include <cstdint>

namespace nolimits {
void WeightSliderCommand::start_modifying() {
    auto const coaster = park->retain_coaster(coaster_index);
    auto const track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
    if (track_count >= 1) {
        std::int32_t track_position = 0;
        do {
            auto const* const track = coaster->custom_track_at(track_position);
            auto const vertex_count = static_cast<std::int32_t>(track->vertices.size());
            for (std::int32_t vertex_position = 0; vertex_position < vertex_count; ++vertex_position) {
                auto* const vertex = track->vertex(vertex_position);
                if (vertex->pick_selected(0)) {
                    custom_track_index = track_position;
                    vertex_index = vertex_position;
                    previous_weight = static_cast<float>(vertex->weight);
                    break;
                }
            }
            ++track_position;
        } while (vertex_index == -1 && track_position < track_count);
    }
}

void WeightSliderCommand::modify_to(double value) {
    weight = static_cast<float>(value);
    engine::JobState job_state;
    this->execute(&job_state);
}

void WeightSliderCommand::stop_modifying() {}
}
