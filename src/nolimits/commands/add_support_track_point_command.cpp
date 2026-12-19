#include "nolimits/commands/add_support_track_point_command.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {
namespace {
constexpr std::uint32_t free_prefab_kind = 1;

constexpr std::uint32_t SUPPORT_CHANGES = 8;
}

AddSupportTrackPointCommand::AddSupportTrackPointCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index,
                                                             double new_step_coord, std::uint32_t kind, std::uint8_t new_properties, double size,
                                                             std::uint32_t new_color, bool new_dims_tunnel, engine::FilePath const* path,
                                                             std::array<double, 3> const* new_parameters)
    : ParkCommandWithIndex(owner),
      step_coord(new_step_coord),
      coaster_index(new_coaster_index),
      track_index(new_track_index),
      color(new_color),
      properties(new_properties),
      dims_tunnel(new_dims_tunnel) {
    prefab.path.assign(*path);
    prefab.kind = kind;
    prefab.size = size;
    if (new_parameters != nullptr) {
        parameters = *new_parameters;
    }
    auto const* name = "Add Rail Connector";
    if (kind == free_prefab_kind && !prefab.path.text.empty()) {
        name = "Add Support Prefab";
    }
    set_name(name);
}

bool AddSupportTrackPointCommand::execute(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const track = coaster->custom_track_at(track_index);
    auto connector = std::make_unique<SupportRailConnector>(&prefab, properties, color, dims_tunnel);
    connector->parameters = parameters;
    engine::IntrusivePointer<SupportTrackPoint> const point{new SupportTrackPoint(step_coord, std::move(connector))};
    point_index = static_cast<std::int32_t>(track->track_points.size());
    track->add_track_point(point.get());
    coaster->add_changes(SUPPORT_CHANGES);
    return true;
}

void AddSupportTrackPointCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const track = coaster->custom_track_at(track_index);
    track->remove_track_point(point_index);
    coaster->add_changes(SUPPORT_CHANGES);
}

std::int32_t AddSupportTrackPointCommand::inserted_element_index() const {
    return point_index;
}

engine::IntrusivePointer<NLCommand> AddSupportTrackPointCommand::create(Park* park, std::int32_t coaster_index, std::int32_t track_index,
                                                                        double step_coord, double size, std::uint32_t kind, std::uint8_t properties,
                                                                        std::uint32_t color, bool dims_tunnel, engine::FilePath const* path,
                                                                        std::array<double, 3> const* parameters) {
    return engine::IntrusivePointer<NLCommand>{
        new AddSupportTrackPointCommand(park, coaster_index, track_index, step_coord, kind, properties, size, color, dims_tunnel, path, parameters)};
}
}
