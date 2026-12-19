#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

struct Park;
struct TrackPoint;

struct TrackPointMemento {
    engine::IntrusivePointer<engine::RefObject> track_point;
    engine::IntrusivePointer<engine::RefObject> memento;
};

engine::IntrusivePointer<NLCommand> create_splitup_custom_track_command(Park* park, std::int32_t coaster_index, std::int32_t track_index,
                                                                  std::int32_t vertex_index);
engine::IntrusivePointer<NLCommand> create_splitup_socket_command(Park* park, std::int32_t coaster_index, std::int32_t special_track_index,
                                                            std::int32_t connection_index);
engine::IntrusivePointer<NLCommand> create_splitup_plug_command(Park* park, std::int32_t coaster_index, std::int32_t special_track_index,
                                                          std::int32_t connection_index);

}
