#include "nolimits/commands/vertex_properties_command.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/command_creation.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"

#include <cstdint>

namespace nolimits {
engine::IntrusivePointer<NLCommand> VertexPropertiesCommand::create(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                                    std::int32_t vertex_index, engine::Vector3<double> const& position, double weight,
                                                                    bool locked, bool strict) {
    auto* created = new VertexPropertiesCommand(park);
    created->position = position;
    created->coaster_index = coaster_index;
    created->custom_track_index = custom_track_index;
    created->vertex_index = vertex_index;
    created->weight = weight;
    created->locked = locked;
    created->strict = strict;
    return named_command(created, "Vertex Properties");
}
}
