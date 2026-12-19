#include "nolimits/editor_menu.hpp"

#include "engine/allege.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/park.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_pick_object.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_vertex.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {

template <typename Object>
bool is_selected(Object* object) {
    return object->pick_selected(0);
}

}

template <typename Point, Point* (TrackPoint::*as_point)()>
Point* NLCoaster::selected_track_point(bool* several) const {
    Point* found = nullptr;
    for (auto track_cursor = custom_tracks.begin(); track_cursor != custom_tracks.end(); ++track_cursor) {
        auto const& track_points = (*track_cursor)->track_points;
        for (auto const& track_point : track_points) {
            auto* const point = (track_point.get()->*as_point)();
            if (point == nullptr) {
                continue;
            }
            if (!is_selected(point)) {
                continue;
            }
            if (found != nullptr) {
                set_several(several, true);
                return nullptr;
            }
            found = point;
        }
    }
    set_several(several, false);
    return found;
}

TrackTriggerPoint* NLCoaster::selected_track_trigger_point(bool* several) const {
    return selected_track_point<TrackTriggerPoint, &TrackPoint::as_track_trigger_point>(several);
}

NL4DParameterPoint* NLCoaster::selected_four_dimensional_parameter_point(bool* several) const {
    return selected_track_point<NL4DParameterPoint, &TrackPoint::as_four_dimensional_parameter_point>(several);
}

NLSpecialTrack* NLCoaster::selected_special_track(bool* several) const {
    NLSpecialTrack* found = nullptr;
    for (auto cursor = special_tracks.begin(); cursor != special_tracks.end(); ++cursor) {
        auto* const special_track = cursor->get();
        if (!is_selected(special_track->pick_object.get())) {
            continue;
        }
        if (found != nullptr) {
            set_several(several, true);
            return nullptr;
        }
        found = special_track;
    }
    set_several(several, false);
    return found;
}

RollPoint* NLCoaster::selected_roll_point(bool* several) const {
    RollPoint* found = nullptr;
    for (auto cursor = custom_tracks.begin(); cursor != custom_tracks.end(); ++cursor) {
        auto* const track = cursor->get();
        auto const roll_point_total = track->roll_point_count(false, false);
        for (std::int32_t roll_index = 0; roll_index < roll_point_total; ++roll_index) {
            auto* const roll_point = track->roll_point(roll_index, false, false);
            if (!is_selected(roll_point)) {
                continue;
            }
            if (found != nullptr) {
                set_several(several, true);
                return nullptr;
            }
            found = roll_point;
        }
        auto const closed = track->closed_circuit;
        auto* const start_roll_point = track->start_roll_point.get();
        auto* const end_roll_point = track->end_roll_point.get();
        RollPoint* current = found;
        RollPoint* candidate = found;
        auto vertex_path = false;
        if (start_roll_point == nullptr) {
            candidate = found;
            current = end_roll_point;
        } else {
            if (is_selected(start_roll_point)) {
                current = start_roll_point;
                if (found != nullptr) {
                    set_several(several, true);
                    return nullptr;
                }
            }
            vertex_path = !closed && track->previous_special_track == nullptr;
            if (!vertex_path) {
                candidate = current;
                current = end_roll_point;
            } else {
                auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
                if (vertex_total < 2) {
                    candidate = current;
                } else if (!is_selected(checked_vertex(track->vertices, 0))) {
                    candidate = current;
                } else {
                    if (current != nullptr) {
                        set_several(several, true);
                        return nullptr;
                    }
                    candidate = start_roll_point;
                }
                current = end_roll_point;
            }
        }
        if (current == nullptr) {
            found = candidate;
            continue;
        }
        RollPoint* kept = candidate;
        if (is_selected(current)) {
            kept = current;
            if (candidate != nullptr) {
                set_several(several, true);
                return nullptr;
            }
            if (closed) {
                found = kept;
                continue;
            }
        } else if (closed) {
            found = kept;
            continue;
        }
        if (track->next_special_track != nullptr) {
            found = kept;
            continue;
        }
        auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
        if (vertex_total < 2) {
            found = kept;
            continue;
        }
        if (!is_selected(checked_vertex(track->vertices, static_cast<std::uint32_t>(vertex_total - 1)))) {
            found = kept;
            continue;
        }
        if (kept != nullptr) {
            set_several(several, true);
            return nullptr;
        }
        found = current;
    }
    set_several(several, false);
    return found;
}

bool CustomTrack::selected_vertex_range(std::int32_t* first_selected, std::int32_t* last_selected) const {
    auto const& vertices = this->vertices;
    auto const count = static_cast<std::int32_t>(vertices.size());
    if (count < 2) {
        return false;
    }
    auto const total = static_cast<std::uint32_t>(vertices.size());
    auto const last_index = static_cast<std::uint32_t>(count - 1);
    std::int32_t selected_count = 0;
    std::int32_t start = -1;
    std::int32_t end = -1;
    for (std::uint64_t index = 0; index != total; ++index) {
        if (!is_selected(checked_vertex(vertices, index))) {
            if (start != -1 && end == -1) {
                end = static_cast<std::int32_t>(index) - 1;
            }
            continue;
        }
        ++selected_count;
        if (start == -1) {
            start = static_cast<std::int32_t>(index);
        }
        if (end == -1 && last_index == index) {
            end = static_cast<std::int32_t>(index);
        }
    }
    if (selected_count == count) {
        *first_selected = 0;
        *last_selected = count - 1;
        return true;
    }
    if (selected_count < 2) {
        return false;
    }
    auto const checked_trailing_vertices_unselected = [&](std::uint64_t index) {
        for (; index < static_cast<std::uint64_t>(count); ++index) {
            if (is_selected(checked_vertex(vertices, index))) {
                return false;
            }
        }
        return true;
    };
    if (closed_circuit != 0 && start == 0) {
        start = 0;
        for (std::uint32_t index = last_index; true; --index) {
            if (!is_selected(checked_vertex(vertices, index))) {
                break;
            }
            start = static_cast<std::int32_t>(index);
            if (index == 0) {
                start = 0;
                break;
            }
        }
        if (start > end) {
            for (auto index = static_cast<std::int64_t>(end) + 1; index != start; ++index) {
                if (is_selected(checked_vertex(vertices, static_cast<std::size_t>(index)))) {
                    return false;
                }
            }
        } else if (!checked_trailing_vertices_unselected(static_cast<std::uint64_t>(static_cast<std::int64_t>(end) + 1))) {
            return false;
        }
    } else if (!checked_trailing_vertices_unselected(static_cast<std::uint64_t>(static_cast<std::int64_t>(end) + 1))) {
        return false;
    }
    *first_selected = start;
    *last_selected = end;
    return true;
}

bool NLCoaster::selected_vertex_series(std::int32_t* track_index, std::int32_t* first_vertex, std::int32_t* last_vertex) const {
    *track_index = -1;
    *first_vertex = -1;
    *last_vertex = -1;
    auto const track_count = static_cast<std::int32_t>(custom_tracks.size());
    if (track_count < 1) {
        return false;
    }
    std::int32_t selected_total = 0;
    auto const track_total = static_cast<std::uint32_t>(custom_tracks.size());
    for (std::uint64_t track_position = 0; track_position != track_total; ++track_position) {
        ASSERT_VECTOR_INDEX(track_position, custom_tracks.size());
        auto const* const track = custom_tracks[track_position].get();
        auto const& vertices = track->vertices;
        auto const vertex_count = static_cast<std::int32_t>(vertices.size());
        auto const vertex_total = static_cast<std::uint32_t>(vertices.size());
        if (track->closed_circuit == 0) {
            if (vertex_count < 1) {
                continue;
            }
            auto const last_index = static_cast<std::uint32_t>(vertex_count - 1);
            std::int32_t start = -1;
            std::int32_t end = -1;
            std::int32_t previous = -1;
            for (std::uint64_t index = 0; index != vertex_total; ++index) {
                auto const* const vertex = checked_vertex(vertices, index);
                if (!is_selected(vertex) || vertex->locked) {
                    continue;
                }
                auto const stored_track_index = *track_index;
                if (stored_track_index == -1) {
                    *track_index = static_cast<std::int32_t>(track_position);
                } else if (track_position != static_cast<std::uint32_t>(stored_track_index)) {
                    return false;
                }
                if (track->previous_special_track != nullptr && index == 0) {
                    return false;
                }
                if (track->next_special_track != nullptr && last_index == index) {
                    return false;
                }
                if (previous == -1) {
                    start = static_cast<std::int32_t>(index);
                } else if (static_cast<std::int32_t>(index) - 1 != previous) {
                    return false;
                }
                ++selected_total;
                previous = static_cast<std::int32_t>(index);
                end = static_cast<std::int32_t>(index);
            }
            if (previous != -1) {
                *first_vertex = start;
                *last_vertex = end;
            }
            continue;
        }
        if (vertex_count < 1) {
            continue;
        }
        std::int32_t gap = 0;
        std::int32_t run_length = 0;
        std::int32_t start = -1;
        std::int32_t end = -1;
        for (std::uint64_t index = 0; index != vertex_total; ++index) {
            auto const* const vertex = checked_vertex(vertices, index);
            if (is_selected(vertex) && !vertex->locked) {
                if (gap != 0) {
                    if (*first_vertex != -1) {
                        return false;
                    }
                    run_length = 0;
                    start = static_cast<std::int32_t>(index);
                }
                ++run_length;
                auto const stored_track_index = *track_index;
                gap = 0;
                if (stored_track_index == -1) {
                    *track_index = static_cast<std::int32_t>(track_position);
                } else if (track_position != static_cast<std::uint32_t>(stored_track_index)) {
                    return false;
                }
                continue;
            }
            if (run_length != 0) {
                if (*last_vertex != -1) {
                    return false;
                }
                gap = 0;
                end = static_cast<std::int32_t>(index) - 1;
            }
            run_length = 0;
            ++gap;
        }
        if (start == -1) {
            if (end == -1) {
                continue;
            }
            start = 0;
        } else if (end == -1) {
            end = vertex_count - 1;
        }
        if (end == -1) {
            continue;
        }
        auto const wrapped = end < start ? vertex_count : 0;
        selected_total = end - start + wrapped + 1;
        if (selected_total == vertex_count) {
            return false;
        }
        *first_vertex = start;
        *last_vertex = end;
    }
    return selected_total > 2;
}

}
